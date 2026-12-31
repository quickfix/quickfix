/****************************************************************************
** Copyright (c) 2001-2014
**
** This file is part of the QuickFIX FIX Engine
**
** This file may be distributed under the terms of the quickfixengine.org
** license as defined by quickfixengine.org and appearing in the file
** LICENSE included in the packaging of this file.
**
** This file is provided AS IS with NO WARRANTY OF ANY KIND, INCLUDING THE
** WARRANTY OF DESIGN, MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE.
**
** See http://www.quickfixengine.org/LICENSE for licensing information.
**
** Contact ask@quickfixengine.org if any conditions of this licensing are
** not clear to you.
**
****************************************************************************/

#ifdef _MSC_VER

#include "stdafx.h"

#include "SocketMonitor.h"
#include "Utility.h"
#include <algorithm>
#include <exception>
#include <iostream>
#include <set>

namespace FIX {
SocketMonitor::SocketMonitor(int timeout)
    : m_timeout(timeout) {
  socket_init();

  std::pair<socket_handle, socket_handle> sockets = socket_createpair();
  m_signal = sockets.first;
  m_interrupt = sockets.second;
  socket_setnonblock(m_signal);
  socket_setnonblock(m_interrupt);
  m_readSockets.insert(m_interrupt);

  m_timeval.tv_sec = 0;
  m_timeval.tv_usec = 0;
#ifndef SELECT_DECREMENTS_TIME
  m_ticks = Clock::now();
#endif
}

SocketMonitor::~SocketMonitor() {
  for (socket_handle socket : m_readSockets) {
    socket_close(socket);
  }
  for (socket_handle socket : m_connectSockets) {
    socket_close(socket);
  }
  while (!m_dropped.empty()) {
    socket_close(m_dropped.front());
    m_dropped.pop();
  }

  socket_close(m_signal);
  socket_term();
}

bool SocketMonitor::addConnect(socket_handle s) {
  socket_setnonblock(s);
  Sockets::iterator i = m_connectSockets.find(s);
  if (i != m_connectSockets.end()) {
    return false;
  }

  m_connectSockets.insert(s);
  return true;
}

bool SocketMonitor::addRead(socket_handle s) {
  socket_setnonblock(s);
  Sockets::iterator i = m_readSockets.find(s);
  if (i != m_readSockets.end()) {
    return false;
  }

  m_readSockets.insert(s);
  return true;
}

bool SocketMonitor::addWrite(socket_handle s) {
  if (m_readSockets.find(s) == m_readSockets.end()) {
    return false;
  }

  socket_setnonblock(s);
  Sockets::iterator i = m_writeSockets.find(s);
  if (i != m_writeSockets.end()) {
    return false;
  }

  m_writeSockets.insert(s);
  return true;
}

bool SocketMonitor::isMonitored(socket_handle socket) const {
  return m_readSockets.count(socket) || m_writeSockets.count(socket) || m_connectSockets.count(socket);
}

bool SocketMonitor::drop(socket_handle socket) {
  if (isMonitored(socket)) {
    shutdown(socket, 2);
    m_readSockets.erase(socket);
    m_writeSockets.erase(socket);
    m_connectSockets.erase(socket);
    m_dropped.push(socket);
    return true;
  }
  return false;
}

void SocketMonitor::close(socket_handle socket) {
  if (isMonitored(socket)) {
    m_readSockets.erase(socket);
    m_writeSockets.erase(socket);
    m_connectSockets.erase(socket);
    socket_close(socket);
  }
}

inline timeval *SocketMonitor::getTimeval(bool poll, double timeout) {
  if (poll) {
    m_timeval.tv_sec = 0;
    m_timeval.tv_usec = 0;
    return &m_timeval;
  }

  timeout = m_timeout;

  if (!timeout) {
    return 0;
  }
#ifdef SELECT_MODIFIES_TIMEVAL
  if (!m_timeval.tv_sec && !m_timeval.tv_usec && timeout) {
    m_timeval.tv_sec = timeout;
  }
  return &m_timeval;
#else
  const double elapsed = std::chrono::duration_cast<std::chrono::duration<double>>(Clock::now() - m_ticks).count();
  if (elapsed >= timeout || elapsed == 0.0) {
    m_ticks = Clock::now();
    m_timeval.tv_sec = 0;
    m_timeval.tv_usec = (long)(timeout * 1000000);
  } else {
    m_timeval.tv_sec = 0;
    m_timeval.tv_usec = (long)((timeout - elapsed) * 1000000);
  }
  return &m_timeval;
#endif
}

bool SocketMonitor::sleepIfEmpty(bool poll) {
  if (poll) {
    return false;
  }

  if (m_readSockets.empty() && m_writeSockets.empty() && m_connectSockets.empty()) {
    process_sleep(m_timeout);
    return true;
  } else {
    return false;
  }
}

void SocketMonitor::requestDrop(socket_handle socket) {
  if (m_blockingThread == std::this_thread::get_id()) {
    drop(socket);
  } else {
    {
      Locker locker(m_dropRequestsMutex);
      m_dropRequests.insert(socket);
    }
    signal(INVALID_SOCKET_HANDLE);
  }
}

void SocketMonitor::processDropRequests() {
  Sockets requests;
  {
    Locker locker(m_dropRequestsMutex);
    requests.swap(m_dropRequests);
  }

  for (socket_handle socket : requests) {
    drop(socket);
  }
}

void SocketMonitor::processDropped(Strategy &strategy) {
  while (!m_dropped.empty()) {
    strategy.onError(*this, m_dropped.front());
    socket_close(m_dropped.front());
    m_dropped.pop();
  }
}

void SocketMonitor::signal(socket_handle socket) { socket_send(m_signal, (char *)&socket, sizeof(socket)); }

void SocketMonitor::unsignal(socket_handle s) {
  Sockets::iterator i = m_writeSockets.find(s);
  if (i == m_writeSockets.end()) {
    return;
  }

  m_writeSockets.erase(s);
}

void SocketMonitor::block(Strategy &strategy, bool poll, double timeout) {
  m_blockingThread = std::this_thread::get_id();
  processDropRequests();

  if (!m_dropped.empty()) {
    processDropped(strategy);
    return;
  }

  fd_set readSet;
  FD_ZERO(&readSet);
  buildSet(m_readSockets, readSet);
  fd_set writeSet;
  FD_ZERO(&writeSet);
  buildSet(m_connectSockets, writeSet);
  buildSet(m_writeSockets, writeSet);
  fd_set exceptSet;
  FD_ZERO(&exceptSet);
  buildSet(m_connectSockets, exceptSet);

  if (sleepIfEmpty(poll)) {
    strategy.onTimeout(*this);
    return;
  }

  int result = select(FD_SETSIZE, &readSet, &writeSet, &exceptSet, getTimeval(poll, timeout));

  if (result == 0) {
    strategy.onTimeout(*this);
    return;
  } else if (result > 0) {
    processExceptSet(strategy, exceptSet);
    processWriteSet(strategy, writeSet);
    processReadSet(strategy, readSet);
    processDropped(strategy);
  } else {
    strategy.onError(*this);
  }
}

void SocketMonitor::processReadSet(Strategy &strategy, fd_set &readSet) {
  for (unsigned i = 0; i < readSet.fd_count; ++i) {
    socket_handle readSocket = readSet.fd_array[i];
    if (readSocket == m_interrupt) {
      socket_handle socket = 0;
      socket_recv(readSocket, (char *)&socket, sizeof(socket));
      addWrite(socket);
    } else if (isMonitored(readSocket)) {
      strategy.onEvent(*this, readSocket);
    }
  }
}

void SocketMonitor::processWriteSet(Strategy &strategy, fd_set &writeSet) {
  for (unsigned i = 0; i < writeSet.fd_count; ++i) {
    socket_handle writeSocket = writeSet.fd_array[i];
    if (m_connectSockets.find(writeSocket) != m_connectSockets.end()) {
      m_connectSockets.erase(writeSocket);
      m_readSockets.insert(writeSocket);
      strategy.onConnect(*this, writeSocket);
    } else if (isMonitored(writeSocket)) {
      strategy.onWrite(*this, writeSocket);
    }
  }
}

void SocketMonitor::processExceptSet(Strategy &strategy, fd_set &exceptSet) {
  for (unsigned i = 0; i < exceptSet.fd_count; ++i) {
    socket_handle exceptSocket = exceptSet.fd_array[i];
    if (isMonitored(exceptSocket)) {
      strategy.onError(*this, exceptSocket);
    }
  }
}

void SocketMonitor::buildSet(const Sockets &sockets, fd_set &watchSet) {
  Sockets::const_iterator iter;
  for (iter = sockets.begin(); iter != sockets.end(); ++iter) {
    FD_SET(*iter, &watchSet);
  }
}
} // namespace FIX

#endif