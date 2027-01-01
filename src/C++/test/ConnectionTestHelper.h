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

#pragma once

#include "TestHelper.h"
#include <Session.h>
#include <ThreadedSocketAcceptor.h>
#include <ThreadedSocketConnection.h>
#include <Utility.h>
#include <fix42/Logon.h>
#include <fix42/TestRequest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "catch_amalgamated.hpp"

namespace FIX {
inline const std::string LOCAL_ADDRESS = "127.0.0.1";
inline const std::string OTHER_ADDRESS = "192.0.2.1";
inline const std::string DENY_EVENT = "Deny connections to the acceptor from " + LOCAL_ADDRESS;
inline const std::string ALLOW_EVENT = "Allows connections to the acceptor from " + LOCAL_ADDRESS;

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

class SocketLibrary {
public:
  SocketLibrary() { socket_init(); }
  ~SocketLibrary() { socket_term(); }
  SocketLibrary(const SocketLibrary &) = delete;
  SocketLibrary &operator=(const SocketLibrary &) = delete;
};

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

inline uint16_t findFreePort() {
  socket_handle socket = socket_createAcceptor(0, true);
  REQUIRE(socket != INVALID_SOCKET_HANDLE);
  uint16_t port = socket_hostport(socket);
  destroySocket(socket);
  return port;
}

inline bool isAcceptingConnections(uint16_t port) {
  socket_handle socket = createSocket(port, LOCAL_ADDRESS.c_str());
  if (socket == INVALID_SOCKET_HANDLE) {
    return false;
  }
  destroySocket(socket);
  return true;
}

inline SessionSettings createSettings(uint16_t port, const std::string &additionalSettings) {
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

inline std::string createExpiredCertificateSettings() {
  const std::string certificatePath = TestSettings::specPath + "/../bin/cfg/certs/127_0_0_1_server";
  return "ServerCertificateFile=" + certificatePath + ".crt\nServerCertificateKeyFile=" + certificatePath + ".key\n";
}

inline std::string createMessage(Message &&message, SEQNUM sequenceNumber) {
  message.getHeader().setField(SenderCompID("TW"));
  message.getHeader().setField(TargetCompID("ISLD"));
  message.getHeader().setField(MsgSeqNum(sequenceNumber));
  message.getHeader().setField(SendingTime::now());
  return message.toString();
}

inline std::string createLogon(SEQNUM sequenceNumber) {
  return createMessage(FIX42::Logon(EncryptMethod(0), HeartBtInt(30)), sequenceNumber);
}

inline std::string createTestRequest(SEQNUM sequenceNumber) {
  return createMessage(FIX42::TestRequest(TestReqID("STILL-CONNECTED")), sequenceNumber);
}

inline bool isLogon(const std::string &received) { return received.find("\00135=A\001") != std::string::npos; }

inline bool isTestRequestReply(const std::string &received) {
  return received.find("112=STILL-CONNECTED\001") != std::string::npos;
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

  std::string receive() {
    fd_set readSet;
    FD_ZERO(&readSet);
    FD_SET(m_socket, &readSet);
    struct timeval timeout = {0, 200000};
    if (select(static_cast<int>(m_socket) + 1, &readSet, nullptr, nullptr, &timeout) <= 0) {
      return "";
    }

    char buffer[4096];
    ssize_t size = socket_recv(m_socket, buffer, sizeof(buffer));
    return size > 0 ? std::string(buffer, size) : "";
  }

  bool isDisconnected() { return socket_disconnected(m_socket); }

private:
  socket_handle m_socket;
};

struct SessionFixture : public SocketLibrary {
  explicit SessionFixture(const std::string &additionalSettings = "")
      : port(findFreePort()),
        settings(createSettings(port, additionalSettings)),
        sessionID("FIX.4.2", "ISLD", "TW") {}

  void setSequenceNumbers() {
    session->setNextSenderMsgSeqNum(7);
    session->setNextTargetMsgSeqNum(5);
  }

  void checkUntouched() {
    CHECK(session->getExpectedSenderNum() == 7);
    CHECK(session->getExpectedTargetNum() == 5);
    CHECK_FALSE(session->receivedLogon());
    CHECK_FALSE(session->sentLogon());
    CHECK_FALSE(Session::isSessionRegistered(sessionID));
    CHECK(application.logonCount == 0);
    CHECK(application.logoutCount == 0);
    CHECK(application.toAdminCount == 0);
    CHECK(application.fromAdminCount == 0);
  }

  void checkStillLoggedOn() {
    CHECK(session->isLoggedOn());
    CHECK(Session::isSessionRegistered(sessionID));
    CHECK(session->getExpectedSenderNum() == 2);
    CHECK(session->getExpectedTargetNum() == 2);
    CHECK(application.logonCount == 1);
    CHECK(application.logoutCount == 0);
  }

  void checkEvents(long deniedCount, long allowedCount) {
    CHECK(logFactory.count(DENY_EVENT) == deniedCount);
    CHECK(logFactory.count(ALLOW_EVENT) == allowedCount);
  }

  uint16_t port;
  CountingApplication application;
  MemoryStoreFactory storeFactory;
  EventLogFactory logFactory;
  SessionSettings settings;
  SessionID sessionID;
  Session *session = nullptr;
};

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
};
} // namespace FIX
