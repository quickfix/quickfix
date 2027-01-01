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
#pragma warning(disable : 4503 4355 4786)
#include "stdafx.h"
#else
#include "config.h"
#endif

#include <SocketMonitor.h>
#include <Utility.h>

#include <atomic>
#include <thread>
#include <utility>
#ifndef _MSC_VER
#include <fcntl.h>
#endif

#include "catch_amalgamated.hpp"

using namespace FIX;

namespace {
class DroppingStrategy : public SocketMonitor::Strategy {
public:
  void onConnect(SocketMonitor &, socket_handle) override {}
  void onEvent(SocketMonitor &monitor, socket_handle socket) override {
    ++eventCount;
    monitor.drop(socket);
  }
  void onWrite(SocketMonitor &monitor, socket_handle socket) override {
    ++eventCount;
    monitor.drop(socket);
  }
  void onError(SocketMonitor &monitor, socket_handle socket) override {
    monitor.drop(socket);
    droppedSocket = socket;
    droppingThread = std::this_thread::get_id();
  }
  void onError(SocketMonitor &) override {}

  int eventCount = 0;
  std::atomic<socket_handle> droppedSocket{INVALID_SOCKET_HANDLE};
  std::atomic<std::thread::id> droppingThread{};
};

bool isClosedByPeer(socket_handle socket) {
  char buffer = 0;
  return socket_recv(socket, &buffer, sizeof(buffer)) == 0;
}
} // namespace

TEST_CASE("SocketMonitorDropTests") {
  SocketMonitor monitor(1);
  DroppingStrategy strategy;
  const std::pair<socket_handle, socket_handle> sockets = socket_createpair();
  REQUIRE(monitor.addRead(sockets.first));

  SECTION("RequestedByOtherThread_DroppedByBlockingThread") {
    std::atomic<bool> finished{false};
    std::thread blockingThread([&]() {
      while (!finished) {
        monitor.block(strategy);
      }
    });
    const std::thread::id blockingThreadID = blockingThread.get_id();
    process_sleep(0.1);

    monitor.requestDrop(sockets.first);
    CHECK(isClosedByPeer(sockets.second));
    finished = true;
    blockingThread.join();
    CHECK(strategy.droppedSocket == sockets.first);
    CHECK(strategy.droppingThread.load() == blockingThreadID);
    CHECK(monitor.numSockets() == 0);
  }

  SECTION("RequestedByBlockingThread_DroppedImmediately") {
    monitor.block(strategy, true);

    monitor.requestDrop(sockets.first);
    CHECK(monitor.numSockets() == 0);
    CHECK(isClosedByPeer(sockets.second));
  }

  SECTION("DroppedWhileHandlingEvent_NoFurtherEvents") {
    REQUIRE(monitor.addWrite(sockets.first));
    REQUIRE(socket_send(sockets.second, "x", 1) == 1);

    monitor.block(strategy);
    CHECK(strategy.eventCount == 1);
    CHECK(strategy.droppedSocket == sockets.first);
  }

  socket_close(sockets.second);
}

TEST_CASE("SocketMonitorTests") {
  SocketMonitor monitor;
  int socket = 101;

  SECTION("addWrite_ReadSocketDoesNotExist_False") {
    CHECK(!monitor.addWrite(socket));

    socket_close(socket);
  }

  SECTION("addWrite_WriteSocketAlreadyExists_False") {
    CHECK(monitor.addRead(socket));
    CHECK(monitor.addWrite(socket));
    CHECK(!monitor.addWrite(socket));

    socket_close(socket);
  }

  SECTION("Unsignal_SocketExists_WriteSocketErased") {
    CHECK(monitor.addRead(socket));
    CHECK(monitor.addWrite(socket));
    CHECK(monitor.addConnect(socket));

    monitor.signal(socket);
    monitor.unsignal(socket);

    socket_close(socket);
  }

  SECTION("Unsignal_SocketDoesNotExist_WriteSocketErased") {
    CHECK(monitor.addRead(socket));
    CHECK(monitor.addConnect(socket));

    monitor.signal(socket);
    monitor.unsignal(socket);

    socket_close(socket);
  }
}

#ifndef _MSC_VER
TEST_CASE("SocketMonitorDestructorTests") {
  SECTION("destructor_ConnectPending_SocketClosed") {
    socket_handle socket = socket_createConnector();
    REQUIRE(socket != INVALID_SOCKET_HANDLE);
    {
      SocketMonitor monitor;
      CHECK(monitor.addConnect(socket));
    }
    CHECK(-1 == fcntl(socket, F_GETFD));
  }
}
#endif
