#ifndef FIX50SP2_TRADINGSESSIONSTATUSREQUEST_H
#define FIX50SP2_TRADINGSESSIONSTATUSREQUEST_H

#include "Message.h"

namespace FIX50SP2
{

  class TradingSessionStatusRequest : public Message
  {
  public:
    TradingSessionStatusRequest() : Message(MsgType()) {}
    TradingSessionStatusRequest(const FIX::Message& m) : Message(m) {}
    TradingSessionStatusRequest(const Message& m) : Message(m) {}
    TradingSessionStatusRequest(const TradingSessionStatusRequest&) = default;
    TradingSessionStatusRequest(TradingSessionStatusRequest&&) = default;
    TradingSessionStatusRequest& operator=(const TradingSessionStatusRequest&) = default;
    TradingSessionStatusRequest& operator=(TradingSessionStatusRequest&&) = default;
    static FIX::MsgType MsgType() { return FIX::MsgType("g"); }

    TradingSessionStatusRequest(
      const FIX::TradSesReqID& aTradSesReqID,
      const FIX::SubscriptionRequestType& aSubscriptionRequestType )
    : Message(MsgType())
    {
      set(aTradSesReqID);
      set(aSubscriptionRequestType);
    }

    FIELD_SET(*this, FIX::TradSesReqID);
    FIELD_SET(*this, FIX::MarketID);
    FIELD_SET(*this, FIX::MarketSegmentID);
    FIELD_SET(*this, FIX::VenueType);
    FIELD_SET(*this, FIX::TradingSessionID);
    FIELD_SET(*this, FIX::TradingSessionSubID);
    FIELD_SET(*this, FIX::TradSesMethod);
    FIELD_SET(*this, FIX::TradSesMode);
    FIELD_SET(*this, FIX::TradingSessionEnvironment);
    FIELD_SET(*this, FIX::NoTradingServices);
    class NoTradingServices: public FIX::Group
    {
    public:
    NoTradingServices() : FIX::Group(3134,3135,FIX::message_order(3135,3136,0)) {}
      FIELD_SET(*this, FIX::TradingServiceType);
      FIELD_SET(*this, FIX::TradingServiceDesc);
    };
    FIELD_SET(*this, FIX::SubscriptionRequestType);
    FIELD_SET(*this, FIX::SecurityExchange);
  };

}

#endif
