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

#include "TestHelper.h"
#include <Session.h>
#include <SocketAcceptor.h>
#include <ThreadedSocketAcceptor.h>
#include <ThreadedSocketConnection.h>
#include <Utility.h>
#include <fix42/Logon.h>
#include <fix42/TestRequest.h>

#if (HAVE_SSL > 0)
#include <SSLSocketAcceptor.h>
#include <ThreadedSSLSocketAcceptor.h>
#include <UtilitySSL.h>
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#include "catch_amalgamated.hpp"

using namespace FIX;

namespace {
const std::string LOCAL_ADDRESS = "127.0.0.1";
const std::string OTHER_ADDRESS = "192.0.2.1";
const std::string DENY_EVENT = "Deny connections to the acceptor from " + LOCAL_ADDRESS;
const std::string ALLOW_EVENT = "Allows connections to the acceptor from " + LOCAL_ADDRESS;

class CountingApplication : public NullApplication {
public:
  void onLogon(const SessionID &) override { ++logonCount; }
  void onLogout(const SessionID &) override { ++logoutCount; }
  void toAdmin(Message &, const SessionID &) override { ++toAdminCount; }
  void fromAdmin(const Message &, const SessionID &)
      EXCEPT(FieldNotFound, IncorrectDataFormat, IncorrectTagValue, RejectLogon) override {
    ++fromAdminCount;
  }

  std::atomic<int> logonCount{0};
  std::atomic<int> logoutCount{0};
  std::atomic<int> toAdminCount{0};
  std::atomic<int> fromAdminCount{0};
};

/// Collects the events of all logs. Acceptor threads may write while the test reads.
class EventLogFactory : public LogFactory {
public:
  Log *create() override { return new EventLog(*this); }
  Log *create(const SessionID &) override { return new EventLog(*this); }
  void destroy(Log *log) override { delete log; }

  long count(const std::string &event) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return static_cast<long>(std::count(m_events.begin(), m_events.end(), event));
  }

private:
  class EventLog : public NullLog {
  public:
    explicit EventLog(EventLogFactory &factory)
        : m_factory(factory) {}
    void onEvent(const std::string &event) override { m_factory.add(event); }

  private:
    EventLogFactory &m_factory;
  };

  void add(const std::string &event) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_events.push_back(event);
  }

  mutable std::mutex m_mutex;
  std::vector<std::string> m_events;
};

/// Keeps the socket library initialized, which Windows requires before any socket is created.
class SocketLibrary {
public:
  SocketLibrary() { socket_init(); }
  ~SocketLibrary() { socket_term(); }
  SocketLibrary(const SocketLibrary &) = delete;
  SocketLibrary &operator=(const SocketLibrary &) = delete;
};

/// SocketServer reports the configured port, so an ephemeral port (0) would never match a session.
uint16_t findFreePort() {
  socket_handle socket = socket_createAcceptor(0, true);
  REQUIRE(socket != INVALID_SOCKET_HANDLE);
  uint16_t port = socket_hostport(socket);
  destroySocket(socket);
  return port;
}

SessionSettings createSettings(uint16_t port, const std::string &additionalSettings) {
  std::stringstream stream;
  stream << "[DEFAULT]\n"
         << "ConnectionType=acceptor\n"
         << "SocketAcceptPort=" << port << "\n"
         << "SocketReuseAddress=Y\n"
         << "StartTime=00:00:00\n"
         << "EndTime=00:00:00\n"
         << "UseDataDictionary=N\n"
         << "ResetOnDisconnect=Y\n"
         << additionalSettings << "[SESSION]\n"
         << "BeginString=FIX.4.2\n"
         << "SenderCompID=ISLD\n"
         << "TargetCompID=TW\n";
  SessionSettings settings;
  stream >> settings;
  return settings;
}

std::string createMessage(Message &&message, SEQNUM sequenceNumber) {
  message.getHeader().setField(SenderCompID("TW"));
  message.getHeader().setField(TargetCompID("ISLD"));
  message.getHeader().setField(MsgSeqNum(sequenceNumber));
  message.getHeader().setField(SendingTime::now());
  return message.toString();
}

std::string createLogon(SEQNUM sequenceNumber) {
  return createMessage(FIX42::Logon(EncryptMethod(0), HeartBtInt(30)), sequenceNumber);
}

std::string createTestRequest(SEQNUM sequenceNumber) {
  return createMessage(FIX42::TestRequest(TestReqID("STILL-CONNECTED")), sequenceNumber);
}

class TestPeer {
public:
  explicit TestPeer(uint16_t port)
      : m_socket(createSocket(port, LOCAL_ADDRESS.c_str())) {
    REQUIRE(m_socket != INVALID_SOCKET_HANDLE);
  }
  ~TestPeer() { destroySocket(m_socket); }
  TestPeer(const TestPeer &) = delete;
  TestPeer &operator=(const TestPeer &) = delete;

  void send(const std::string &data) {
    REQUIRE(socket_send(m_socket, data.c_str(), data.length()) == static_cast<ssize_t>(data.length()));
  }

  /// Returns whatever arrives within a short period, without blocking on a silent peer.
  std::string receive() {
    std::string received;
    for (int attempt = 0; attempt < 20 && received.empty(); ++attempt) {
      int available = 0;
      if (socket_fionread(m_socket, available) && available > 0) {
        std::vector<char> buffer(available);
        ssize_t size = socket_recv(m_socket, buffer.data(), buffer.size());
        if (size > 0) {
          received.assign(buffer.data(), size);
        }
      } else {
        process_sleep(0.01);
      }
    }
    return received;
  }

  bool isDisconnected() { return socket_disconnected(m_socket); }

private:
  socket_handle m_socket;
};

struct SessionFixture {
  explicit SessionFixture(const std::string &additionalSettings = "")
      : port(findFreePort()),
        settings(createSettings(port, additionalSettings)),
        sessionID("FIX.4.2", "ISLD", "TW") {}

  void setSequenceNumbers(Session &session) {
    session.setNextSenderMsgSeqNum(7);
    session.setNextTargetMsgSeqNum(5);
  }

  void checkUntouched(Session &session) {
    CHECK(session.getExpectedSenderNum() == 7);
    CHECK(session.getExpectedTargetNum() == 5);
    CHECK_FALSE(session.receivedLogon());
    CHECK_FALSE(session.sentLogon());
    CHECK_FALSE(Session::isSessionRegistered(sessionID));
    CHECK(application.logonCount == 0);
    CHECK(application.logoutCount == 0);
    CHECK(application.toAdminCount == 0);
    CHECK(application.fromAdminCount == 0);
  }

  void checkStillLoggedOn(Session &session) {
    CHECK(session.isLoggedOn());
    CHECK(Session::isSessionRegistered(sessionID));
    CHECK(session.getExpectedSenderNum() == 2);
    CHECK(session.getExpectedTargetNum() == 2);
    CHECK(application.logonCount == 1);
    CHECK(application.logoutCount == 0);
  }

  SocketLibrary socketLibrary; // must come first, as finding the port needs a socket
  uint16_t port;
  CountingApplication application;
  MemoryStoreFactory storeFactory;
  EventLogFactory logFactory;
  SessionSettings settings;
  SessionID sessionID;
};

struct SocketAcceptorFixture : public SessionFixture {
  SocketAcceptorFixture()
      : acceptor(application, storeFactory, settings, logFactory) {
    acceptor.poll();
    session = Session::lookupSession(sessionID);
    REQUIRE(session != nullptr);
  }
  ~SocketAcceptorFixture() { acceptor.stop(true); }

  void poll() {
    for (int attempt = 0; attempt < 10; ++attempt) {
      acceptor.poll();
      process_sleep(0.005);
    }
  }

  SocketAcceptor acceptor;
  Session *session = nullptr;
};

/// Drives ThreadedSocketConnection on the test thread, so that each step is deterministic.
struct ThreadedConnectionFixture : public SessionFixture {
  ThreadedConnectionFixture()
      : acceptor(application, storeFactory, settings, logFactory),
        listener(socket_createAcceptor(port, true)) {
    REQUIRE(listener != INVALID_SOCKET_HANDLE);
    session = Session::lookupSession(sessionID);
    REQUIRE(session != nullptr);
  }
  ~ThreadedConnectionFixture() { destroySocket(listener); }

  std::unique_ptr<ThreadedSocketConnection> accept(const std::set<SessionID> &sessions) {
    socket_handle socket = socket_accept(listener);
    REQUIRE(socket != INVALID_SOCKET_HANDLE);
    return std::make_unique<ThreadedSocketConnection>(socket, sessions, acceptor.getLog());
  }

  ThreadedSocketAcceptor acceptor;
  socket_handle listener;
  Session *session = nullptr;
};
} // namespace

TEST_CASE("AllowedRemoteAddressesTests") {
  SECTION("SocketAcceptor_DisallowedAddress_SessionIsUntouched") {
    SocketAcceptorFixture fixture;
    fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS});
    fixture.setSequenceNumbers(*fixture.session);

    TestPeer client(fixture.port);
    client.send(createLogon(5) + createTestRequest(6));
    fixture.poll();

    CHECK(client.receive().empty());
    CHECK(client.isDisconnected());
    fixture.checkUntouched(*fixture.session);
    CHECK(fixture.logFactory.count(DENY_EVENT) == 1);
    CHECK(fixture.logFactory.count(ALLOW_EVENT) == 0);

    // The session stays available to an allowed peer.
    fixture.session->setAllowedRemoteAddresses({LOCAL_ADDRESS});
    TestPeer allowedClient(fixture.port);
    allowedClient.send(createLogon(5));
    fixture.poll();
    CHECK(allowedClient.receive().find("\00135=A\001") != std::string::npos);
    CHECK(fixture.session->isLoggedOn());
  }

  SECTION("SocketAcceptor_AllowedAddress_LogsOn") {
    SocketAcceptorFixture fixture;
    SECTION("Listed") { fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS, LOCAL_ADDRESS}); }
    SECTION("NoRestriction") { fixture.session->setAllowedRemoteAddresses({}); }

    TestPeer client(fixture.port);
    client.send(createLogon(1));
    fixture.poll();

    CHECK(client.receive().find("\00135=A\001") != std::string::npos);
    fixture.checkStillLoggedOn(*fixture.session);
    CHECK(fixture.logFactory.count(ALLOW_EVENT) == 1);
    CHECK(fixture.logFactory.count(DENY_EVENT) == 0);
  }

  SECTION("SocketAcceptor_DisallowedAddress_ActiveSessionIsUndisturbed") {
    SocketAcceptorFixture fixture;
    fixture.session->setAllowedRemoteAddresses({LOCAL_ADDRESS});
    TestPeer activeClient(fixture.port);
    activeClient.send(createLogon(1));
    fixture.poll();
    REQUIRE(activeClient.receive().find("\00135=A\001") != std::string::npos);

    fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS});
    TestPeer deniedClient(fixture.port);
    deniedClient.send(createLogon(2));
    fixture.poll();

    CHECK(deniedClient.receive().empty());
    CHECK(deniedClient.isDisconnected());
    fixture.checkStillLoggedOn(*fixture.session);

    activeClient.send(createTestRequest(2));
    fixture.poll();
    CHECK(activeClient.receive().find("112=STILL-CONNECTED\001") != std::string::npos);
  }

  SECTION("ThreadedSocketConnection_DisallowedAddress_BufferedMessagesAreNotProcessed") {
    ThreadedConnectionFixture fixture;
    fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS});
    fixture.setSequenceNumbers(*fixture.session);

    TestPeer client(fixture.port);
    auto connection = fixture.accept({fixture.sessionID});
    client.send(createLogon(5) + createLogon(5) + createTestRequest(6));

    CHECK_FALSE(connection->read());
    CHECK(connection->getSession() == nullptr);
    CHECK(client.receive().empty());
    CHECK(client.isDisconnected());
    fixture.checkUntouched(*fixture.session);
    CHECK(fixture.logFactory.count(DENY_EVENT) == 1);
    CHECK(fixture.logFactory.count(ALLOW_EVENT) == 0);

    connection.reset();
    fixture.checkUntouched(*fixture.session);
  }

  SECTION("ThreadedSocketConnection_AllowedAddress_LogsOn") {
    ThreadedConnectionFixture fixture;
    SECTION("Listed") { fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS, LOCAL_ADDRESS}); }
    SECTION("NoRestriction") { fixture.session->setAllowedRemoteAddresses({}); }

    TestPeer client(fixture.port);
    auto connection = fixture.accept({fixture.sessionID});
    client.send(createLogon(1));

    CHECK(connection->read());
    CHECK(client.receive().find("\00135=A\001") != std::string::npos);
    fixture.checkStillLoggedOn(*fixture.session);
    CHECK(fixture.logFactory.count(ALLOW_EVENT) == 1);
    CHECK(fixture.logFactory.count(DENY_EVENT) == 0);

    connection.reset();
    CHECK_FALSE(Session::isSessionRegistered(fixture.sessionID));
  }

  SECTION("ThreadedSocketConnection_DisallowedAddress_ActiveSessionIsUndisturbed") {
    ThreadedConnectionFixture fixture;
    fixture.session->setAllowedRemoteAddresses({LOCAL_ADDRESS});
    TestPeer activeClient(fixture.port);
    auto activeConnection = fixture.accept({fixture.sessionID});
    activeClient.send(createLogon(1));
    REQUIRE(activeConnection->read());
    REQUIRE(activeClient.receive().find("\00135=A\001") != std::string::npos);

    fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS});
    TestPeer deniedClient(fixture.port);
    auto deniedConnection = fixture.accept({fixture.sessionID});
    deniedClient.send(createLogon(2));

    CHECK_FALSE(deniedConnection->read());
    CHECK(fixture.logFactory.count(DENY_EVENT) == 1);
    deniedConnection.reset();
    CHECK(deniedClient.receive().empty());
    CHECK(deniedClient.isDisconnected());
    fixture.checkStillLoggedOn(*fixture.session);

    activeClient.send(createTestRequest(2));
    CHECK(activeConnection->read());
    CHECK(activeClient.receive().find("112=STILL-CONNECTED\001") != std::string::npos);
  }

  SECTION("ThreadedSocketConnection_SessionNotOnPort_BufferedMessagesAreNotProcessed") {
    ThreadedConnectionFixture fixture;
    fixture.setSequenceNumbers(*fixture.session);

    TestPeer client(fixture.port);
    auto connection = fixture.accept({});
    client.send(createLogon(5) + createLogon(5));

    CHECK_FALSE(connection->read());
    CHECK(connection->getSession() == nullptr);
    CHECK(client.receive().empty());
    CHECK(client.isDisconnected());
    fixture.checkUntouched(*fixture.session);
  }
}

#if (HAVE_SSL > 0)

namespace {
std::atomic<int> freedSSLObjectCount{0};

void onSSLObjectFreed(void *, void *, CRYPTO_EX_DATA *, int, long, void *) { ++freedSSLObjectCount; }

/// OpenSSL calls back for every SSL object in the process that is freed once an index is registered.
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

/// Uses the expired example certificate for 127.0.0.1 in this repository, which the test peer does not verify.
std::string createCertificateSettings() {
  const std::string certificatePath = TestSettings::specPath + "/../bin/cfg/certs/127_0_0_1_server";
  return "ServerCertificateFile=" + certificatePath + ".crt\nServerCertificateKeyFile=" + certificatePath + ".key\n";
}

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

  /// Returns the first data that arrives, or nothing if the acceptor ends the TLS session.
  std::string receive() {
    std::string received;
    waitFor([&]() {
      char buffer[4096];
      ERR_clear_error(); // SSL_get_error also reports errors left behind by the other peers of this thread
      int size = SSL_read(m_ssl.get(), buffer, sizeof(buffer));
      if (size > 0) {
        received.assign(buffer, size);
        return true;
      }
      return SSL_get_error(m_ssl.get(), size) != SSL_ERROR_WANT_READ;
    });
    return received;
  }

  /// Checks that the TCP connection itself is closed, although this peer never answers the TLS close_notify.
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

/// Runs the acceptor on its own threads, as an application does.
template <typename AcceptorType> struct SSLAcceptorFixture : public SessionFixture {
  SSLAcceptorFixture()
      : SessionFixture(createCertificateSettings()),
        acceptor(application, storeFactory, settings, logFactory),
        session(Session::lookupSession(sessionID)) {
    REQUIRE(session != nullptr);
  }
  ~SSLAcceptorFixture() { acceptor.stop(true); }

  void checkLogsOn(TestTLSPeer &peer, SEQNUM sequenceNumber) {
    peer.send(createLogon(sequenceNumber));
    REQUIRE(peer.receive().find("\00135=A\001") != std::string::npos);
    REQUIRE(waitFor([&]() { return application.logonCount == 1 && Session::isSessionRegistered(sessionID); }));
  }

  AcceptorType acceptor;
  Session *session;
};
} // namespace

TEMPLATE_TEST_CASE("AllowedRemoteAddressesSSLTests", "", SSLSocketAcceptor, ThreadedSSLSocketAcceptor) {
  SSLAcceptorFixture<TestType> fixture;

  SECTION("DisallowedAddress_SessionIsUntouched") {
    fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS});
    fixture.setSequenceNumbers(*fixture.session);
    fixture.acceptor.start();
    countFreedSSLObjects();

    {
      TestTLSPeer peer(fixture.port);
      peer.send(createLogon(5) + createLogon(5) + createTestRequest(6));

      CHECK(peer.receive().empty());
      CHECK(peer.isDisconnected());
      CHECK(waitFor([]() { return freedSSLObjectCount == 1; }));
      fixture.checkUntouched(*fixture.session);
      CHECK(fixture.logFactory.count(DENY_EVENT) == 1);
      CHECK(fixture.logFactory.count(ALLOW_EVENT) == 0);
    }

    // The session stays available to an allowed peer.
    fixture.session->setAllowedRemoteAddresses({LOCAL_ADDRESS});
    TestTLSPeer allowedPeer(fixture.port);
    fixture.checkLogsOn(allowedPeer, 5);
    CHECK(fixture.session->isLoggedOn());
    CHECK(freedSSLObjectCount == 2); // the denied connection and its peer
  }

  SECTION("AllowedAddress_LogsOn") {
    SECTION("Listed") { fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS, LOCAL_ADDRESS}); }
    SECTION("NoRestriction") { fixture.session->setAllowedRemoteAddresses({}); }
    fixture.acceptor.start();

    TestTLSPeer peer(fixture.port);
    fixture.checkLogsOn(peer, 1);
    fixture.checkStillLoggedOn(*fixture.session);
    CHECK(fixture.logFactory.count(ALLOW_EVENT) == 1);
    CHECK(fixture.logFactory.count(DENY_EVENT) == 0);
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
    fixture.checkStillLoggedOn(*fixture.session);
    // The non-threaded acceptor already rejects any second connection to an active session as "Session not found".
    CHECK(fixture.logFactory.count(DENY_EVENT) == (std::is_same<TestType, ThreadedSSLSocketAcceptor>::value ? 1 : 0));

    activePeer.send(createTestRequest(2));
    CHECK(activePeer.receive().find("112=STILL-CONNECTED\001") != std::string::npos);
  }
}

#endif
