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

#include <HttpConnection.h>
#include <HttpMessage.h>
#include <Utility.h>

#ifndef _MSC_VER
#include <fcntl.h>
#include <unistd.h>
#endif

#include "catch_amalgamated.hpp"

using namespace FIX;

TEST_CASE("HttpMessageTests") {
  SECTION("setString") {
    HttpMessage object;

    static const char *strGood1 = "GET / HTTP/1.0\r\nContent Type: text/html\r\n\r\n";
    static const char *strGood2 = "GET /another/url HTTP/1.0\r\nContent Type: text/html\r\n\r\n";
    static const char *strGoodWithParameters
        = "GET /some/url?p1=one&p2=two&p3=three HTTP/1.0\r\nContent Type: text/html\r\n\r\n";
    static const char *strGoodWithEmptyParameters
        = "GET /some/url?p1=&p2=&p3= HTTP/1.0\r\nContent Type: text/html\r\n\r\n";
    static const char *strBad1 = "GEB /some/url HTTP/1.0\r\nContent Type: text/html\r\n\r\n";
    static const char *strBad2 = "GET /some/url HTTB/1.0\r\nContent Type: text/html\r\n\r\n";
    static const char *strBad3 = "GEB /some/url HTTB/1.0\r\nContent Type: text/html\r\n\r\n";

    object.setString(strGood1);
    CHECK("/" == object.getRootString());
    CHECK(0U == object.getParameters().size());

    object.setString(strGood2);
    CHECK("/another/url" == object.getRootString());
    CHECK(0U == object.getParameters().size());

    object.setString(strGoodWithParameters);
    CHECK("/some/url" == object.getRootString());
    CHECK(3U == object.getParameters().size());
    CHECK("one" == object.getParameters().find("p1")->second);
    CHECK("two" == object.getParameters().find("p2")->second);
    CHECK("three" == object.getParameters().find("p3")->second);

    object.setString(strGoodWithEmptyParameters);
    CHECK("/some/url" == object.getRootString());
    CHECK(3U == object.getParameters().size());
    CHECK("" == object.getParameters().find("p1")->second);
    CHECK("" == object.getParameters().find("p2")->second);
    CHECK("" == object.getParameters().find("p3")->second);

    CHECK_THROWS_AS(object.setString(strBad1), InvalidMessage);
    CHECK_THROWS_AS(object.setString(strBad2), InvalidMessage);
    CHECK_THROWS_AS(object.setString(strBad3), InvalidMessage);
  }

  SECTION("HttpConnection_InvalidSocket_SafeNoOp") {
    HttpConnection connection(INVALID_SOCKET_HANDLE);
    CHECK(connection.getSocket() == INVALID_SOCKET_HANDLE);
    CHECK(!connection.read());
  }

  SECTION("HttpConnection_ClosesSocketExactlyOnce") {
    std::pair<socket_handle, socket_handle> sockets = socket_createpair();
    REQUIRE(socket_isValid(sockets.first));
    REQUIRE(socket_isValid(sockets.second));

    std::string request;
    SECTION("valid request") { request = "GET / HTTP/1.1\r\n\r\n"; }
    SECTION("invalid method") { request = "GEB / HTTP/1.1\r\n\r\n"; }
    REQUIRE(socket_send(sockets.second, request.c_str(), request.length()) == (ssize_t)request.length());

    socket_handle reusedDescriptor = INVALID_SOCKET_HANDLE;
    {
      HttpConnection connection(sockets.first);
      CHECK(!connection.read());

      // The response has been sent and the socket closed, so its descriptor can be handed out again.
#ifndef _MSC_VER
      int nullDevice = ::open("/dev/null", O_RDONLY);
      reusedDescriptor = nullDevice == sockets.first ? nullDevice : ::fcntl(nullDevice, F_DUPFD, sockets.first);
      if (nullDevice != reusedDescriptor) {
        ::close(nullDevice);
      }
      REQUIRE(reusedDescriptor == sockets.first);
#endif
      CHECK(!connection.read());
    }

#ifndef _MSC_VER
    // The new owner of the descriptor must not have it closed by the connection.
    CHECK(::fcntl(reusedDescriptor, F_GETFD) != -1);
    ::close(reusedDescriptor);
#endif
    socket_close(sockets.second);
  }
}
