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
#include <SocketAcceptor.h>
#include <chrono>

#include "catch_amalgamated.hpp"

using namespace FIX;

namespace {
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
};
} // namespace

TEST_CASE("AllowedRemoteAddressesTests") {
  SECTION("SocketAcceptor_DisallowedAddressSendsPartialMessage_ActiveSessionIsNotBlocked") {
    SocketAcceptorFixture fixture;
    fixture.session->setAllowedRemoteAddresses({LOCAL_ADDRESS});
    TestPeer activeClient(fixture.port);
    activeClient.send(createLogon(1));
    fixture.poll();
    REQUIRE(isLogon(activeClient.receive()));

    fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS});
    TestPeer slowClient(fixture.port);
    slowClient.send("8=FIX.4.2");
    activeClient.send(createTestRequest(2));

    const auto start = std::chrono::steady_clock::now();
    fixture.poll();
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::milliseconds(900));
    CHECK(isTestRequestReply(activeClient.receive()));
    CHECK(fixture.session->isLoggedOn());
  }

  SECTION("SocketAcceptor_FirstMessageArrivesInParts_LogsOn") {
    SocketAcceptorFixture fixture;
    const std::string logon = createLogon(1);

    TestPeer client(fixture.port);
    client.send(logon.substr(0, 20));
    fixture.poll();
    CHECK_FALSE(fixture.session->receivedLogon());

    client.send(logon.substr(20));
    fixture.poll();
    CHECK(isLogon(client.receive()));
    fixture.checkStillLoggedOn();
  }

  SECTION("SocketAcceptor_DisallowedAddress_SessionIsUntouched") {
    SocketAcceptorFixture fixture;
    fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS});
    fixture.setSequenceNumbers();

    TestPeer client(fixture.port);
    client.send(createLogon(5) + createTestRequest(6));
    fixture.poll();

    CHECK(client.receive().empty());
    CHECK(client.isDisconnected());
    fixture.checkUntouched();
    fixture.checkEvents(1, 0);

    fixture.session->setAllowedRemoteAddresses({LOCAL_ADDRESS});
    TestPeer allowedClient(fixture.port);
    allowedClient.send(createLogon(5));
    fixture.poll();
    CHECK(isLogon(allowedClient.receive()));
    CHECK(fixture.session->isLoggedOn());
  }

  SECTION("SocketAcceptor_AllowedAddress_LogsOn") {
    SocketAcceptorFixture fixture;
    SECTION("Listed") { fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS, LOCAL_ADDRESS}); }
    SECTION("NoRestriction") { fixture.session->setAllowedRemoteAddresses({}); }

    TestPeer client(fixture.port);
    client.send(createLogon(1));
    fixture.poll();

    CHECK(isLogon(client.receive()));
    fixture.checkStillLoggedOn();
    fixture.checkEvents(0, 1);
  }

  SECTION("SocketAcceptor_DisallowedAddress_ActiveSessionIsUndisturbed") {
    SocketAcceptorFixture fixture;
    fixture.session->setAllowedRemoteAddresses({LOCAL_ADDRESS});
    TestPeer activeClient(fixture.port);
    activeClient.send(createLogon(1));
    fixture.poll();
    REQUIRE(isLogon(activeClient.receive()));

    fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS});
    TestPeer deniedClient(fixture.port);
    deniedClient.send(createLogon(2));
    fixture.poll();

    CHECK(deniedClient.receive().empty());
    CHECK(deniedClient.isDisconnected());
    fixture.checkStillLoggedOn();

    activeClient.send(createTestRequest(2));
    fixture.poll();
    CHECK(isTestRequestReply(activeClient.receive()));
  }

  SECTION("ThreadedSocketConnection_DisallowedAddress_BufferedMessagesAreNotProcessed") {
    ThreadedConnectionFixture fixture;
    fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS});
    fixture.setSequenceNumbers();

    TestPeer client(fixture.port);
    auto connection = fixture.accept({fixture.sessionID});
    client.send(createLogon(5) + createLogon(5) + createTestRequest(6));

    CHECK_FALSE(connection->read());
    CHECK(connection->getSession() == nullptr);
    CHECK(client.receive().empty());
    CHECK(client.isDisconnected());
    fixture.checkUntouched();
    fixture.checkEvents(1, 0);

    connection.reset();
    fixture.checkUntouched();
  }

  SECTION("ThreadedSocketConnection_AllowedAddress_LogsOn") {
    ThreadedConnectionFixture fixture;
    SECTION("Listed") { fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS, LOCAL_ADDRESS}); }
    SECTION("NoRestriction") { fixture.session->setAllowedRemoteAddresses({}); }

    TestPeer client(fixture.port);
    auto connection = fixture.accept({fixture.sessionID});
    client.send(createLogon(1));

    CHECK(connection->read());
    CHECK(isLogon(client.receive()));
    fixture.checkStillLoggedOn();
    fixture.checkEvents(0, 1);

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
    REQUIRE(isLogon(activeClient.receive()));

    fixture.session->setAllowedRemoteAddresses({OTHER_ADDRESS});
    TestPeer deniedClient(fixture.port);
    auto deniedConnection = fixture.accept({fixture.sessionID});
    deniedClient.send(createLogon(2));

    CHECK_FALSE(deniedConnection->read());
    CHECK(fixture.logFactory.count(DENY_EVENT) == 1);
    deniedConnection.reset();
    CHECK(deniedClient.receive().empty());
    CHECK(deniedClient.isDisconnected());
    fixture.checkStillLoggedOn();

    activeClient.send(createTestRequest(2));
    CHECK(activeConnection->read());
    CHECK(isTestRequestReply(activeClient.receive()));
  }
}
