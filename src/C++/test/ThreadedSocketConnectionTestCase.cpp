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
#ifndef _MSC_VER
#include <csignal>
#include <pthread.h>
#include <thread>
#endif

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
