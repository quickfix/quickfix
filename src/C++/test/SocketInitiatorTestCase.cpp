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
#else
#include "config.h"
#endif

#include "ConnectionTestHelper.h"
#include "TestHelper.h"
#include <SocketAcceptor.h>
#include <SocketInitiator.h>
#include <ThreadedSocketAcceptor.h>
#include <ThreadedSocketInitiator.h>
#if (HAVE_SSL > 0)
#include <SSLSocketAcceptor.h>
#include <SSLSocketInitiator.h>
#include <ThreadedSSLSocketAcceptor.h>
#include <ThreadedSSLSocketInitiator.h>
#endif

#include "catch_amalgamated.hpp"

using namespace FIX;

namespace {
SessionSettings createInitiatorSettings(int port) {
  std::stringstream stream;
  stream << "[DEFAULT]\n"
            "ConnectionType=initiator\n"
            "SocketConnectHost=127.0.0.1\n"
            "SocketConnectPort="
         << port
         << "\n"
            "ReconnectInterval=1\n"
            "HeartBtInt=30\n"
            "StartTime=00:00:00\n"
            "EndTime=00:00:00\n"
            "UseDataDictionary=N\n"
            "ResetOnDisconnect=Y\n"
            "[SESSION]\n"
            "BeginString=FIX.4.2\n"
            "SenderCompID=TW\n"
            "TargetCompID=ISLD\n";
  SessionSettings settings;
  stream >> settings;
  return settings;
}

template <typename AcceptorType, typename InitiatorType>
void checkReconnectsAfterPeerLogsOut(const std::string &acceptorSettings = "") {
  SessionFixture fixture(acceptorSettings);
  AcceptorType acceptor(fixture.application, fixture.storeFactory, fixture.settings, fixture.logFactory);
  NullApplication initiatorApplication;
  InitiatorType initiator(initiatorApplication, fixture.storeFactory, createInitiatorSettings(fixture.port));
  Session *acceptorSession = Session::lookupSession(fixture.sessionID);
  Session *initiatorSession = Session::lookupSession(SessionID("FIX.4.2", "TW", "ISLD"));
  REQUIRE(acceptorSession != nullptr);
  REQUIRE(initiatorSession != nullptr);
  auto isLoggedOn = [&]() { return acceptorSession->isLoggedOn() && initiatorSession->isLoggedOn(); };

  acceptor.start();
  initiator.start();
  CHECK(waitFor(isLoggedOn));

  acceptorSession->logout();
  CHECK(waitFor([&]() { return !acceptorSession->isLoggedOn() && !initiatorSession->isLoggedOn(); }));
  acceptorSession->logon();
  CHECK(waitFor(isLoggedOn));

  initiator.stop(true);
  acceptor.stop(true);
}
} // namespace

TEST_CASE("SocketInitiatorTests") {
  SECTION("PeerLogsOut_Reconnects") { checkReconnectsAfterPeerLogsOut<SocketAcceptor, SocketInitiator>(); }

  SECTION("ThreadedPeerLogsOut_Reconnects") {
    checkReconnectsAfterPeerLogsOut<ThreadedSocketAcceptor, ThreadedSocketInitiator>();
  }

#if (HAVE_SSL > 0)
  SECTION("SSLPeerLogsOut_Reconnects") {
    checkReconnectsAfterPeerLogsOut<SSLSocketAcceptor, SSLSocketInitiator>(createExpiredCertificateSettings());
  }

  SECTION("ThreadedSSLPeerLogsOut_Reconnects") {
    checkReconnectsAfterPeerLogsOut<ThreadedSSLSocketAcceptor, ThreadedSSLSocketInitiator>(
        createExpiredCertificateSettings());
  }
#endif
}
