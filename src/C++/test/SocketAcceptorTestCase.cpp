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

#include "ConnectionTestHelper.h"
#include "TestHelper.h"
#include <SocketAcceptor.h>
#include <ThreadedSocketAcceptor.h>
#include <Utility.h>
#if (HAVE_SSL > 0)
#include <SSLSocketAcceptor.h>
#include <ThreadedSSLSocketAcceptor.h>
#endif
#include <algorithm>
#include <atomic>
#include <fix42/Logon.h>
#include <memory>
#include <set>
#include <sstream>
#include <thread>
#include <vector>

#include "catch_amalgamated.hpp"

using namespace FIX;

TEST_CASE("SocketAcceptorTests") {
  TestApplication application;
  MemoryStoreFactory factory;
  socket_handle socket;

  SessionSettings settings;
  std::string input = "[DEFAULT]\n"
                      "ConnectionType=acceptor\n"
                      "SocketAcceptPort=0\n"
                      "SocketReuseAddress=Y\n"
                      "SendBufferSize=1024\n"
                      "ReceiveBufferSize=1024\n"
                      "StartTime=00:00:00\n"
                      "EndTime=00:00:00\n"
                      "UseDataDictionary=N\n"
                      "CheckLatency=N\n"
                      "[SESSION]\n"
                      "BeginString=FIX.4.2\n"
                      "SenderCompID=ISLD\n"
                      "TargetCompID=TW\n"
                      "[SESSION]\n"
                      "BeginString=FIX.4.1\n"
                      "SenderCompID=ISLD\n"
                      "TargetCompID=WT\n";
  std::stringstream stream(input);
  stream >> settings;

  SocketAcceptor object(application, factory, settings);
  object.poll();
  socket = createSocket(object.sessionToPort().find(SessionID("FIX.4.2", "ISLD", "TW"))->second, "127.0.0.1");
  object.poll();

  SECTION("receivePartialMessage") {
    std::string firstPart = "8=FIX.4.29=28235=834=2369=31450"
                            "52=20041209-15:35:32.68749=TW50=G56=ISLD"
                            "60=20041209-15:35:3259=055=GE54=148=BLA000060467"
                            "107=BLF5167=FUT44=9740.0041=040=239=038=10"
                            "37=20041209004077151=10150=020=09717=67960"
                            "17=0068712004120909353214=011=000679606=0432=20041209"
                            "1=1234567810=1458=F";

    std::string secondPart = "IX.4.29=34035=834=3369=31450"
                             "52=20041209-15:35:32.69249=TW50=G56=ISLD"
                             "60=20041209-15:35:3259=055=GE54=148=CME000060467"
                             "107=BLF5167=FUT44=9740.0041=040=239=238=10"
                             "37=20041209004077337=0C032=1031=9740.00151=0150=2"
                             "20=09717=6796017=00687220041209093532TN0002843"
                             "75=2004120914=011=00067960375=BLA030A16=0"
                             "432=200412091=1234567810=217";

    FIX42::Logon logon;
    logon.getHeader().set(SenderCompID("TW"));
    logon.getHeader().set(TargetCompID("ISLD"));
    logon.getHeader().set(MsgSeqNum(1));
    logon.getHeader().set(SendingTime::now());
    logon.set(HeartBtInt(30));

    CHECK(socket_send(socket, logon.toString().c_str(), (int)strlen(logon.toString().c_str())));
    object.poll();
    CHECK(socket_send(socket, firstPart.c_str(), (int)strlen(firstPart.c_str())));
    object.poll();
    CHECK(socket_send(socket, secondPart.c_str(), (int)strlen(secondPart.c_str())));
    object.poll();
  }

  object.stop(true);
  destroySocket(socket);
}

namespace {
class SocketOpener {
public:
  SocketOpener()
      : m_thread([this]() {
          while (!m_finished) {
            m_sockets.push_back(socket_createConnector());
            process_sleep(0.01);
          }
        }) {}
  ~SocketOpener() {
    finish();
    for (socket_handle socket : std::set<socket_handle>(m_sockets.begin(), m_sockets.end())) {
      socket_close(socket);
    }
  }

  void finish() {
    m_finished = true;
    if (m_thread.joinable()) {
      m_thread.join();
    }
  }

  bool areAllSocketsStillOpen() const {
    const std::set<socket_handle> uniqueSockets(m_sockets.begin(), m_sockets.end());
    return uniqueSockets.size() == m_sockets.size()
           && std::all_of(m_sockets.begin(), m_sockets.end(), [](socket_handle socket) {
                int noDelay = 0;
                return socket_getsockopt(socket, TCP_NODELAY, noDelay) == 0;
              });
  }

private:
  std::atomic<bool> m_finished{false};
  std::vector<socket_handle> m_sockets;
  std::thread m_thread;
};
} // namespace

TEST_CASE("SocketAcceptorStopTests") {
  SessionFixture fixture;
  SocketAcceptor acceptor(fixture.application, fixture.storeFactory, fixture.settings, fixture.logFactory);

  SECTION("Started_ClosesPort") {
    acceptor.start();
    REQUIRE(isAcceptingConnections(fixture.port));

    acceptor.stop();
    CHECK_FALSE(isAcceptingConnections(fixture.port));
  }

  SECTION("Started_LeavesSocketsOpenedDuringStopOpen") {
    acceptor.start();
    SocketOpener opener;

    acceptor.stop();
    opener.finish();
    CHECK(opener.areAllSocketsStillOpen());
  }

  SECTION("Blocked_ReturnsFromBlockAndClosesPort") {
    std::thread blockingThread([&]() { acceptor.block(); });
    process_sleep(0.2);
    const bool acceptedBeforeStop = isAcceptingConnections(fixture.port);

    acceptor.stop();
    blockingThread.join();
    CHECK(acceptedBeforeStop);
    CHECK_FALSE(isAcceptingConnections(fixture.port));
  }

  SECTION("PeerStillConnected_AcceptsConnectionsAfterRestart") {
    for (int start = 0; start < 3; ++start) {
      acceptor.start();
      TestPeer peer(fixture.port);
      peer.send(createLogon(1));
      CHECK(waitFor([&]() { return isLogon(peer.receive()); }));
      TestPeer idlePeer(fixture.port);
      process_sleep(0.1);
      acceptor.stop(true);
    }
  }

  SECTION("Polled_ClosesPort") {
    acceptor.poll();
    REQUIRE(isAcceptingConnections(fixture.port));

    acceptor.stop();
    CHECK_FALSE(isAcceptingConnections(fixture.port));
  }
}

TEST_CASE("SocketAcceptorStopLoggedOnTests") {
  SessionFixture fixture("LogoutTimeout=30\n");
  SocketAcceptor acceptor(fixture.application, fixture.storeFactory, fixture.settings, fixture.logFactory);

  SECTION("PeerIgnoresLogout_LogsSessionOut") {
    acceptor.start();
    TestPeer peer(fixture.port);
    peer.send(createLogon(1));
    REQUIRE(isLogon(peer.receive()));

    acceptor.stop(true);
    CHECK_FALSE(Session::lookupSession(fixture.sessionID)->isLoggedOn());
    CHECK(fixture.application.logoutCount == 1);
  }
}

TEST_CASE("SocketAcceptorDestructorTests") {
  SessionFixture fixture;
  auto acceptor = std::make_unique<SocketAcceptor>(
      fixture.application,
      fixture.storeFactory,
      fixture.settings,
      fixture.logFactory);

  SECTION("Polled_ClosesConnections") {
    acceptor->poll();
    TestPeer peer(fixture.port);
    peer.send(createLogon(1));
    CHECK(waitFor([&]() {
      acceptor->poll();
      return Session::lookupSession(fixture.sessionID)->isLoggedOn();
    }));
    acceptor->stop(true);

    acceptor.reset();
    CHECK(waitFor([&]() {
      peer.receive();
      return peer.isDisconnected();
    }));
  }
}

TEST_CASE("SocketAcceptorResetTests") {
  SessionFixture fixture;
  SocketAcceptor acceptor(fixture.application, fixture.storeFactory, fixture.settings, fixture.logFactory);
  Session *session = Session::lookupSession(fixture.sessionID);
  REQUIRE(session != nullptr);
  acceptor.start();

  SECTION("ResetByOtherThread_PeerCanLogOnAgain") {
    for (int connection = 0; connection < 20; ++connection) {
      TestPeer peer(fixture.port);
      peer.send(createLogon(1));
      REQUIRE(isLogon(peer.receive()));

      session->reset();
    }
  }

  acceptor.stop(true);
}

namespace {
std::string getAddressInUseError() {
#ifdef _MSC_VER
  WSASetLastError(WSAEADDRINUSE);
#else
  errno = EADDRINUSE;
#endif
  return socket_error();
}

template <typename AcceptorType> void checkFailedStart(const std::string &additionalSettings = "") {
  SocketLibrary socketLibrary;
  socket_handle portHolder = socket_createAcceptor(0, false);
  REQUIRE(socket_isValid(portHolder));
  const auto usedPort = static_cast<uint16_t>(socket_hostport(portHolder));
  const uint16_t freePort = findFreePort();

  std::stringstream stream;
  stream << "[DEFAULT]\nConnectionType=acceptor\nSocketReuseAddress=N\nStartTime=00:00:00\nEndTime=00:00:00\n"
         << "UseDataDictionary=N\nBeginString=FIX.4.2\nSenderCompID=ISLD\n"
         << additionalSettings << "[SESSION]\nTargetCompID=FIRST\nSocketAcceptPort=" << freePort
         << "\n[SESSION]\nTargetCompID=SECOND\nSocketAcceptPort=" << usedPort << "\n";
  SessionSettings settings;
  stream >> settings;
  CountingApplication application;
  MemoryStoreFactory storeFactory;
  AcceptorType acceptor(application, storeFactory, settings);

  std::string error;
  try {
    acceptor.start();
  } catch (RuntimeError &exception) {
    error = exception.what();
  }
  CHECK_THAT(error, Catch::Matchers::ContainsSubstring(getAddressInUseError()));
  CHECK_FALSE(isAcceptingConnections(freePort));

  socket_close(portHolder);
  CHECK_NOTHROW(acceptor.start());
  CHECK(waitFor([&]() { return isAcceptingConnections(freePort) && isAcceptingConnections(usedPort); }));
  acceptor.stop(true);
}
} // namespace

TEST_CASE("AcceptorFailedStartTests") {
  SECTION("SocketAcceptor_ClosesPortsAndStartsLater") { checkFailedStart<SocketAcceptor>(); }

  SECTION("ThreadedSocketAcceptor_ClosesPortsAndStartsLater") { checkFailedStart<ThreadedSocketAcceptor>(); }

#if (HAVE_SSL > 0)
  SECTION("SSLSocketAcceptor_ClosesPortsAndStartsLater") {
    checkFailedStart<SSLSocketAcceptor>(createExpiredCertificateSettings());
  }

  SECTION("ThreadedSSLSocketAcceptor_ClosesPortsAndStartsLater") {
    checkFailedStart<ThreadedSSLSocketAcceptor>(createExpiredCertificateSettings());
  }
#endif
}
