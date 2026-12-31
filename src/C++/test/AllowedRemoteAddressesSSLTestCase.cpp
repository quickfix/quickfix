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

#if (HAVE_SSL > 0)

#include "ConnectionTestHelper.h"
#include <SSLSocketAcceptor.h>
#include <ThreadedSSLSocketAcceptor.h>
#include <UtilitySSL.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

#ifndef _MSC_VER
#include <unistd.h>
#endif

#include "catch_amalgamated.hpp"

using namespace FIX;

namespace {
std::atomic<int> freedSSLObjectCount{0};

void onSSLObjectFreed(void *, void *, CRYPTO_EX_DATA *, int, long, void *) { ++freedSSLObjectCount; }

void countFreedSSLObjects() {
  static const int index = SSL_get_ex_new_index(0, nullptr, nullptr, nullptr, &onSSLObjectFreed);
  REQUIRE(index >= 0);
  freedSSLObjectCount = 0;
}

template <typename Condition> bool waitFor(Condition condition) {
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (!condition()) {
    if (std::chrono::steady_clock::now() > deadline) {
      return false;
    }
    process_sleep(0.01);
  }
  return true;
}

std::string createExpiredCertificateSettings() {
  const std::string certificatePath = TestSettings::specPath + "/../bin/cfg/certs/127_0_0_1_server";
  return "ServerCertificateFile=" + certificatePath + ".crt\nServerCertificateKeyFile=" + certificatePath + ".key\n";
}

void clearErrorsLeftByOtherPeers() { ERR_clear_error(); }

class TestTLSPeer {
public:
  explicit TestTLSPeer(uint16_t port)
      : m_socket(createSocket(port, LOCAL_ADDRESS.c_str())),
        m_context(SSL_CTX_new(TLS_client_method()), &SSL_CTX_free),
        m_ssl(SSL_new(m_context.get()), &SSL_free) {
    REQUIRE(m_socket != INVALID_SOCKET_HANDLE);
    REQUIRE(SSL_set_fd(m_ssl.get(), static_cast<int>(m_socket)) == 1);
    REQUIRE(SSL_connect(m_ssl.get()) == 1);
    socket_setnonblock(m_socket);
  }
  ~TestTLSPeer() { destroySocket(m_socket); }
  TestTLSPeer(const TestTLSPeer &) = delete;
  TestTLSPeer &operator=(const TestTLSPeer &) = delete;

  void send(const std::string &data) {
    REQUIRE(SSL_write(m_ssl.get(), data.c_str(), static_cast<int>(data.length())) == static_cast<int>(data.length()));
  }

  std::string receive() {
    std::string received;
    waitFor([&]() {
      char buffer[4096];
      clearErrorsLeftByOtherPeers();
      int size = SSL_read(m_ssl.get(), buffer, sizeof(buffer));
      if (size > 0) {
        received.assign(buffer, size);
        return true;
      }
      return SSL_get_error(m_ssl.get(), size) != SSL_ERROR_WANT_READ;
    });
    return received;
  }

  bool isDisconnected() {
    return waitFor([&]() {
      fd_set readSet;
      FD_ZERO(&readSet);
      FD_SET(m_socket, &readSet);
      struct timeval timeout = {0, 0};
      char buffer[4096];
      return select(static_cast<int>(m_socket) + 1, &readSet, nullptr, nullptr, &timeout) > 0
             && socket_recv(m_socket, buffer, sizeof(buffer)) <= 0;
    });
  }

private:
  socket_handle m_socket;
  std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)> m_context;
  std::unique_ptr<SSL, decltype(&SSL_free)> m_ssl;
};

#ifndef _MSC_VER
std::string createSessionsOnSeparatePorts(int sessionCount) {
  std::string sessions;
  for (int session = 0; session < sessionCount; ++session) {
    sessions += "[SESSION]\nBeginString=FIX.4.2\nSenderCompID=ISLD\nTargetCompID=PORT" + std::to_string(session)
                + "\nSocketAcceptPort=" + std::to_string(findFreePort()) + "\n";
  }
  return sessions;
}

class DescriptorReuser {
public:
  DescriptorReuser()
      : m_thread([this]() {
          std::vector<int> descriptors(50);
          while (!m_finished && !m_wasClosedByOtherThread) {
            for (int &descriptor : descriptors) {
              descriptor = dup(STDERR_FILENO);
            }
            for (int descriptor : descriptors) {
              if (close(descriptor) == -1) {
                m_wasClosedByOtherThread = true;
              }
            }
          }
        }) {}
  ~DescriptorReuser() { finish(); }

  void finish() {
    m_finished = true;
    if (m_thread.joinable()) {
      m_thread.join();
    }
  }

  bool wasClosedByOtherThread() const { return m_wasClosedByOtherThread; }

private:
  std::atomic<bool> m_finished{false};
  std::atomic<bool> m_wasClosedByOtherThread{false};
  std::thread m_thread;
};
#endif

template <typename AcceptorType> struct SSLAcceptorFixture : public SessionFixture {
  explicit SSLAcceptorFixture(const std::string &additionalSettings = "")
      : SessionFixture(createExpiredCertificateSettings() + additionalSettings),
        acceptor(application, storeFactory, settings, logFactory) {
    session = Session::lookupSession(sessionID);
    REQUIRE(session != nullptr);
  }
  ~SSLAcceptorFixture() { acceptor.stop(true); }

  void checkLogsOn(TestTLSPeer &peer, SEQNUM sequenceNumber) {
    peer.send(createLogon(sequenceNumber));
    REQUIRE(isLogon(peer.receive()));
    REQUIRE(waitFor([&]() { return application.logonCount == 1 && Session::isSessionRegistered(sessionID); }));
  }

  AcceptorType acceptor;
};

const std::string UNRESTRICTED_SESSION = "[SESSION]\n"
                                         "BeginString=FIX.4.2\n"
                                         "SenderCompID=ISLD\n"
                                         "TargetCompID=UNRESTRICTED\n";
} // namespace

TEST_CASE("SSLSocketAcceptorTests") {
  SECTION("AddressDisallowedByEverySession_RejectedBeforeHandshake") {
    SSLAcceptorFixture<SSLSocketAcceptor> fixture;
    fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS});
    fixture.setSequenceNumbers();
    fixture.acceptor.start();

    TestPeer silentPeer(fixture.port);
    CHECK(waitFor([&]() { return fixture.logFactory.count(DENY_EVENT) == 1; }));
    CHECK(silentPeer.isDisconnected());
    fixture.checkUntouched();
  }

  SECTION("PartialFirstMessage_ActiveSessionIsNotBlocked") {
    SSLAcceptorFixture<SSLSocketAcceptor> fixture;
    fixture.acceptor.start();
    TestTLSPeer activePeer(fixture.port);
    fixture.checkLogsOn(activePeer, 1);

    TestTLSPeer slowPeer(fixture.port);
    slowPeer.send("8=FIX.4.2");
    process_sleep(0.1);

    const auto start = std::chrono::steady_clock::now();
    activePeer.send(createTestRequest(2));
    CHECK(isTestRequestReply(activePeer.receive()));
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::milliseconds(700));
    CHECK(fixture.session->isLoggedOn());
  }

  SECTION("UnfinishedHandshake_ActiveSessionIsNotBlocked") {
    SSLAcceptorFixture<SSLSocketAcceptor> fixture;
    fixture.acceptor.start();
    TestTLSPeer activePeer(fixture.port);
    fixture.checkLogsOn(activePeer, 1);

    TestPeer silentPeer(fixture.port);
    process_sleep(0.1);

    const auto start = std::chrono::steady_clock::now();
    activePeer.send(createTestRequest(2));
    CHECK(isTestRequestReply(activePeer.receive()));
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::milliseconds(700));
    CHECK(fixture.session->isLoggedOn());
  }

  SECTION("UnfinishedHandshake_OtherPeerLogsOn") {
    SSLAcceptorFixture<SSLSocketAcceptor> fixture;
    fixture.acceptor.start();
    TestPeer silentPeer(fixture.port);
    process_sleep(0.1);

    const auto start = std::chrono::steady_clock::now();
    TestTLSPeer peer(fixture.port);
    fixture.checkLogsOn(peer, 1);
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(2));
  }

  SECTION("UnfinishedHandshake_DoesNotDelayStop") {
    SSLAcceptorFixture<SSLSocketAcceptor> fixture;
    fixture.acceptor.start();
    TestPeer silentPeer(fixture.port);
    process_sleep(0.1);

    const auto start = std::chrono::steady_clock::now();
    fixture.acceptor.stop();
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(3));
    CHECK(silentPeer.isDisconnected());
  }

  SECTION("UnfinishedHandshake_DisconnectedAfterTimeout") {
    SSLAcceptorFixture<SSLSocketAcceptor> fixture;
    fixture.acceptor.start();
    countFreedSSLObjects();
    TestPeer silentPeer(fixture.port);

    process_sleep(8);
    CHECK(freedSSLObjectCount == 0);
    CHECK(waitFor([]() { return freedSSLObjectCount == 1; }));
    CHECK(silentPeer.isDisconnected());
  }

  SECTION("FailedHandshake_DisconnectsOnlyThatPeer") {
    SSLAcceptorFixture<SSLSocketAcceptor> fixture;
    fixture.acceptor.start();
    countFreedSSLObjects();
    TestPeer plainTextPeer(fixture.port);
    process_sleep(0.1);
    plainTextPeer.send(createLogon(1));
    CHECK(waitFor([]() { return freedSSLObjectCount == 1; }));

    TestTLSPeer peer(fixture.port);
    fixture.checkLogsOn(peer, 1);
  }

  SECTION("HandshakeLargerThanSendBuffer_LogsOn") {
    SSLAcceptorFixture<SSLSocketAcceptor> fixture("SocketSendBufferSize=512\n");
    fixture.acceptor.start();
    TestTLSPeer peer(fixture.port);
    fixture.checkLogsOn(peer, 1);
  }

  SECTION("FirstMessageArrivesInParts_LogsOn") {
    SSLAcceptorFixture<SSLSocketAcceptor> fixture;
    fixture.acceptor.start();
    const std::string logon = createLogon(1);

    TestTLSPeer peer(fixture.port);
    peer.send(logon.substr(0, 20));
    process_sleep(0.1);
    peer.send(logon.substr(20));
    CHECK(isLogon(peer.receive()));
  }

  SECTION("Stop_ClosesPort") {
    SSLAcceptorFixture<SSLSocketAcceptor> fixture;
    fixture.acceptor.start();
    REQUIRE(isAcceptingConnections(fixture.port));

    fixture.acceptor.stop();
    CHECK_FALSE(isAcceptingConnections(fixture.port));
  }

  SECTION("StopAfterPoll_ClosesPort") {
    SSLAcceptorFixture<SSLSocketAcceptor> fixture;
    fixture.acceptor.poll();
    REQUIRE(isAcceptingConnections(fixture.port));

    fixture.acceptor.stop();
    CHECK_FALSE(isAcceptingConnections(fixture.port));
    CHECK_FALSE(fixture.acceptor.poll());
  }

#ifndef _MSC_VER
  SECTION("Stop_LeavesReusedDescriptorsOpen") {
    SSLAcceptorFixture<SSLSocketAcceptor> fixture(createSessionsOnSeparatePorts(50));
    fixture.acceptor.start();
    DescriptorReuser reuser;

    fixture.acceptor.stop();
    reuser.finish();
    CHECK_FALSE(reuser.wasClosedByOtherThread());
  }
#endif
}

TEMPLATE_TEST_CASE("AllowedRemoteAddressesSSLTests", "", SSLSocketAcceptor, ThreadedSSLSocketAcceptor) {
  SSLAcceptorFixture<TestType> fixture(UNRESTRICTED_SESSION);

  SECTION("DisallowedAddress_SessionIsUntouched") {
    fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS});
    fixture.setSequenceNumbers();
    fixture.acceptor.start();
    countFreedSSLObjects();

    {
      TestTLSPeer peer(fixture.port);
      peer.send(createLogon(5) + createLogon(5) + createTestRequest(6));

      CHECK(peer.receive().empty());
      CHECK(peer.isDisconnected());
      CHECK(waitFor([]() { return freedSSLObjectCount == 1; }));
      fixture.checkUntouched();
      fixture.checkEvents(1, 0);
    }

    fixture.session->setAllowedRemoteAddresses({LOCAL_ADDRESS});
    TestTLSPeer allowedPeer(fixture.port);
    fixture.checkLogsOn(allowedPeer, 5);
    CHECK(fixture.session->isLoggedOn());
    const int deniedConnectionAndItsPeer = 2;
    CHECK(freedSSLObjectCount == deniedConnectionAndItsPeer);
  }

  SECTION("AllowedAddress_LogsOn") {
    SECTION("Listed") { fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS, LOCAL_ADDRESS}); }
    SECTION("NoRestriction") { fixture.session->setAllowedRemoteAddresses({}); }
    fixture.acceptor.start();

    TestTLSPeer peer(fixture.port);
    fixture.checkLogsOn(peer, 1);
    fixture.checkStillLoggedOn();
    fixture.checkEvents(0, 1);
  }

  SECTION("DisallowedAddress_ActiveSessionIsUndisturbed") {
    fixture.session->setAllowedRemoteAddresses({LOCAL_ADDRESS});
    fixture.acceptor.start();
    TestTLSPeer activePeer(fixture.port);
    fixture.checkLogsOn(activePeer, 1);

    fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS});
    TestTLSPeer deniedPeer(fixture.port);
    deniedPeer.send(createLogon(2));
    CHECK(deniedPeer.receive().empty());
    CHECK(deniedPeer.isDisconnected());
    fixture.checkStillLoggedOn();
    const bool secondConnectionReachesAddressCheck = std::is_same<TestType, ThreadedSSLSocketAcceptor>::value;
    CHECK(fixture.logFactory.count(DENY_EVENT) == (secondConnectionReachesAddressCheck ? 1 : 0));

    activePeer.send(createTestRequest(2));
    CHECK(isTestRequestReply(activePeer.receive()));
  }
}

#endif // HAVE_SSL
