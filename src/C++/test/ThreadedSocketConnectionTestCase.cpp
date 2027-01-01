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
#include <ThreadedSocketInitiator.h>
#if (HAVE_SSL > 0)
#include <ThreadedSSLSocketAcceptor.h>
#include <ThreadedSSLSocketInitiator.h>
#endif
#ifndef _MSC_VER
#include <csignal>
#include <pthread.h>
#endif
#include <thread>

#include "catch_amalgamated.hpp"

using namespace FIX;

TEST_CASE("ThreadedSocketConnectionTests") {
  SECTION("SessionNotOnPort_BufferedMessagesAreNotProcessed") {
    ThreadedConnectionFixture fixture;
    fixture.setSequenceNumbers();

    TestPeer client(fixture.port);
    auto connection = fixture.accept({});
    client.send(createLogon(5) + createLogon(5));

    CHECK_FALSE(connection->read());
    CHECK(connection->getSession() == nullptr);
    CHECK(client.receive().empty());
    CHECK(client.isDisconnected());
    fixture.checkUntouched();
  }

#ifndef _MSC_VER
  SECTION("SendInterruptedPartway_SendsMessageOnce") {
    ThreadedConnectionFixture fixture;
    TestPeer client(fixture.port);
    auto connection = fixture.accept({fixture.sessionID});
    client.send(createLogon(1));
    REQUIRE(connection->read());
    REQUIRE(isLogon(client.receive()));

    struct sigaction interruptAction = {};
    struct sigaction previousAction = {};
    interruptAction.sa_handler = [](int) {};
    sigaction(SIGUSR1, &interruptAction, &previousAction);

    const std::string largeValue(8 * 1024 * 1024, 'x');
    FIX42::TestRequest message{TestReqID(largeValue)};
    bool wasSent = false;
    std::thread sender([&]() { wasSent = fixture.session->send(message); });
    process_sleep(0.2);
    pthread_kill(sender.native_handle(), SIGUSR1);

    std::string received;
    for (std::string data = client.receive(); !data.empty(); data = client.receive()) {
      received += data;
    }
    sender.join();
    sigaction(SIGUSR1, &previousAction, nullptr);

    CHECK(wasSent);
    CHECK(received.size() == message.toString().size());
    CHECK((received == message.toString()));
  }
#endif
}

TEST_CASE("ThreadedSocketConnectionDisconnectTests") {
  ThreadedConnectionFixture fixture;
  TestPeer client(fixture.port);
  auto connection = fixture.accept({fixture.sessionID});
  client.send(createLogon(1));
  REQUIRE(connection->read());
  REQUIRE(isLogon(client.receive()));

  SECTION("Disconnect_KeepsSocketNumberUntilDestroyed") {
    connection->disconnect();
    CHECK(client.isDisconnected());

    socket_handle newSocket = socket_createConnector();
    CHECK(newSocket != connection->getSocket());
    socket_close(newSocket);
  }

  SECTION("Disconnect_StopsReading") {
    client.send(createTestRequest(2));
    connection->disconnect();
    CHECK_FALSE(connection->read());
    CHECK_FALSE(isTestRequestReply(client.receive()));
  }

  SECTION("DisconnectByOtherThread_InterruptsBlockedSend") {
    std::atomic<int> sentCount{0};
    std::atomic<bool> isDisconnected{false};
    std::atomic<bool> hasReturned{false};
    std::thread sender([&]() {
      FIX42::TestRequest message{TestReqID(std::string(1024 * 1024, 'x'))};
      while (!isDisconnected) {
        fixture.session->send(message);
        ++sentCount;
      }
      hasReturned = true;
    });
    CHECK(waitFor([&]() {
      const int previousCount = sentCount;
      process_sleep(0.3);
      return sentCount == previousCount;
    }));
    isDisconnected = true;
    CHECK_FALSE(hasReturned);
    connection->disconnect();
    CHECK(waitFor([&]() { return hasReturned.load(); }));
    if (!hasReturned) {
      connection.reset();
    }
    sender.join();
  }
}

namespace {
std::string createInitiatorSettings(const std::string &address, int port) {
  return "[DEFAULT]\nConnectionType=initiator\nSocketConnectHost=" + address
         + "\nSocketConnectPort=" + std::to_string(port)
         + "\nReconnectInterval=1\nHeartBtInt=30\nStartTime=00:00:00\nEndTime=00:00:00\nUseDataDictionary=N\n"
           "[SESSION]\nBeginString=FIX.4.2\nSenderCompID=TW\nTargetCompID=ISLD\n";
}

template <typename InitiatorType> double measureStopWhileConnecting(const std::string &address, int port) {
  NullApplication application;
  MemoryStoreFactory storeFactory;
  std::stringstream stream(createInitiatorSettings(address, port));
  SessionSettings settings;
  stream >> settings;
  InitiatorType initiator(application, storeFactory, settings);
  initiator.start();
  process_sleep(0.5);
  const auto start = std::chrono::steady_clock::now();
  initiator.stop(true);
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

template <typename AcceptorType> void checkStopsWithSilentPeers(const std::string &additionalSettings) {
  SessionFixture fixture(additionalSettings);
  AcceptorType acceptor(fixture.application, fixture.storeFactory, fixture.settings, fixture.logFactory);
  for (int start = 0; start < 2; ++start) {
    acceptor.start();
    REQUIRE(waitFor([&]() { return isAcceptingConnections(fixture.port); }));
    std::vector<std::unique_ptr<TestPeer>> peers;
    for (int peer = 0; peer < 5; ++peer) {
      peers.push_back(std::make_unique<TestPeer>(fixture.port));
    }
    process_sleep(0.1);

    acceptor.stop(true);
    CHECK_FALSE(isAcceptingConnections(fixture.port));
    for (const auto &peer : peers) {
      CHECK(peer->isDisconnected());
    }
  }
}
} // namespace

TEST_CASE("ThreadedStopTests") {
  SocketLibrary socketLibrary;
  const std::string UNREACHABLE_ADDRESS = "192.0.2.1";

  SECTION("InitiatorStillConnecting_StopReturns") {
    CHECK(measureStopWhileConnecting<ThreadedSocketInitiator>(UNREACHABLE_ADDRESS, 5001) < 5);
  }

  SECTION("AcceptorWithSilentPeers_ClosesConnectionsAndRestarts") {
    checkStopsWithSilentPeers<ThreadedSocketAcceptor>("");
  }

  SECTION("AcceptorWithPeerIgnoringLogout_LogsSessionOut") {
    SessionFixture fixture("LogoutTimeout=30\n");
    ThreadedSocketAcceptor acceptor(fixture.application, fixture.storeFactory, fixture.settings, fixture.logFactory);
    acceptor.start();
    REQUIRE(waitFor([&]() { return isAcceptingConnections(fixture.port); }));
    TestPeer peer(fixture.port);
    peer.send(createLogon(1));
    REQUIRE(waitFor([&]() { return isLogon(peer.receive()); }));

    acceptor.stop(true);
    CHECK_FALSE(Session::lookupSession(fixture.sessionID)->isLoggedOn());
    CHECK(fixture.application.logoutCount == 1);
  }

#if (HAVE_SSL > 0)
  SECTION("SSLInitiatorStillConnecting_StopReturns") {
    CHECK(measureStopWhileConnecting<ThreadedSSLSocketInitiator>(UNREACHABLE_ADDRESS, 5001) < 5);
  }

  SECTION("SSLInitiatorWaitingForHandshake_StopReturns") {
    socket_handle silentServer = socket_createAcceptor(0, true);
    const auto port = static_cast<uint16_t>(socket_hostport(silentServer));
    CHECK(measureStopWhileConnecting<ThreadedSSLSocketInitiator>(LOCAL_ADDRESS, port) < 5);
    socket_close(silentServer);
  }

  SECTION("SSLAcceptorWithSilentPeers_ClosesConnectionsAndRestarts") {
    checkStopsWithSilentPeers<ThreadedSSLSocketAcceptor>(createExpiredCertificateSettings());
  }
#endif
}
