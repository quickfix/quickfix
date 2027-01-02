#ifndef FIX50SP2_PARAMETERSETREQUESTACK_H
#define FIX50SP2_PARAMETERSETREQUESTACK_H

#include "Message.h"

namespace FIX50SP2
{

  class ParameterSetRequestAck : public Message
  {
  public:
    ParameterSetRequestAck() : Message(MsgType()) {}
    ParameterSetRequestAck(const FIX::Message& m) : Message(m) {}
    ParameterSetRequestAck(const Message& m) : Message(m) {}
    ParameterSetRequestAck(const ParameterSetRequestAck&) = default;
    ParameterSetRequestAck(ParameterSetRequestAck&&) = default;
    ParameterSetRequestAck& operator=(const ParameterSetRequestAck&) = default;
    ParameterSetRequestAck& operator=(ParameterSetRequestAck&&) = default;
    static FIX::MsgType MsgType() { return FIX::MsgType("EU"); }

    ParameterSetRequestAck(
      const FIX::ParameterSetRequestID& aParameterSetRequestID,
      const FIX::ParameterSetRequestStatus& aParameterSetRequestStatus )
    : Message(MsgType())
    {
      set(aParameterSetRequestID);
      set(aParameterSetRequestStatus);
    }

    FIELD_SET(*this, FIX::ParameterSetRequestID);
    FIELD_SET(*this, FIX::ParameterSetRequestStatus);
    FIELD_SET(*this, FIX::RequestResult);
    FIELD_SET(*this, FIX::RejectText);
    FIELD_SET(*this, FIX::EncodedRejectTextLen);
    FIELD_SET(*this, FIX::EncodedRejectText);
    FIELD_SET(*this, FIX::SubscriptionRequestType);
  };

}

#endif
