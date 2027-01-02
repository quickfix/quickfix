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

#ifndef _MSC_VER

#include "config.h"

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

  m_ticks = Clock::now();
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

inline int SocketMonitor::getTimeval(bool poll, double timeout) {
  if (poll) {
    return 0;
  }

  timeout = m_timeout;

  if (!timeout) {
    return 0;
  }

  const double elapsed = std::chrono::duration_cast<std::chrono::duration<double>>(Clock::now() - m_ticks).count();
  if (elapsed >= timeout || elapsed <= 0.0) {
    m_ticks = Clock::now();
    // timeout is bounded by m_timeout (int seconds); * 1000 fits in int for realistic values.
    return static_cast<int>(timeout * 1000);
  } else {
    return static_cast<int>((timeout - elapsed) * 1000);
  }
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

void SocketMonitor::block(Strategy &strategy, bool should_poll, double timeout) {
  m_blockingThread = std::this_thread::get_id();
  processDropRequests();

  if (!m_dropped.empty()) {
    processDropped(strategy);
    return;
  }

  int pfds_size = m_readSockets.size() + m_connectSockets.size() + m_writeSockets.size();
  struct pollfd pfds[pfds_size];
  buildSet(m_readSockets, pfds, POLLPRI | POLLIN);
  buildSet(m_connectSockets, pfds + m_readSockets.size(), POLLOUT | POLLERR);
  buildSet(m_writeSockets, pfds + m_readSockets.size() + m_connectSockets.size(), POLLOUT);

  if (sleepIfEmpty(should_poll)) {
    strategy.onTimeout(*this);
    return;
  }

  int result;
  do {
    result = poll(pfds, pfds_size, getTimeval(should_poll, timeout));
  } while (result < 0 && errno == EINTR);

  if (result == 0) {
    strategy.onTimeout(*this);
    return;
  } else if (result > 0) {
    processPollList(strategy, pfds, pfds_size);
    processDropped(strategy);
  } else {
    strategy.onError(*this);
  }
}

void SocketMonitor::processRead(Strategy &strategy, socket_handle socket_fd) {
  if (socket_fd == m_interrupt) {
    socket_handle socket = 0;
    recv(socket_fd, (char *)&socket, sizeof(socket), 0);
    addWrite(socket);
  } else if (isMonitored(socket_fd)) {
    strategy.onEvent(*this, socket_fd);
  }
}

void SocketMonitor::processWrite(Strategy &strategy, socket_handle socket_fd) {
  if (m_connectSockets.find(socket_fd) != m_connectSockets.end()) {
    m_connectSockets.erase(socket_fd);
    m_readSockets.insert(socket_fd);
    strategy.onConnect(*this, socket_fd);
  } else if (isMonitored(socket_fd)) {
    strategy.onWrite(*this, socket_fd);
  }
}

void SocketMonitor::processError(Strategy &strategy, socket_handle socket_fd) {
  if (isMonitored(socket_fd)) {
    strategy.onError(*this, socket_fd);
  }
}

void SocketMonitor::processPollList(Strategy &strategy, struct pollfd *pfds, unsigned pfds_size) {
  for (unsigned i = 0; i < pfds_size; ++i) {
    if ((pfds[i].revents & POLLIN) || (pfds[i].revents & POLLPRI)) {
      processRead(strategy, pfds[i].fd);
    }

    if ((pfds[i].revents & POLLOUT)) {
      processWrite(strategy, pfds[i].fd);
    }
    if ((pfds[i].revents & POLLERR) || ((pfds[i].revents & POLLHUP) && !(pfds[i].revents & POLLIN))) {
      processError(strategy, pfds[i].fd);
    }
  }
}

void SocketMonitor::buildSet(const Sockets &sockets, struct pollfd *pfds, short events) {
  Sockets::const_iterator iter;
  unsigned int i = 0;
  for (iter = sockets.begin(); iter != sockets.end(); ++iter) {
    pfds[i].fd = *iter;
    pfds[i].events = events;
    pfds[i].revents = 0;
    i += 1;
  }
}

} // namespace FIX

#endif