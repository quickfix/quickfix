#ifndef FIX50SP2_PARAMETERSETREQUEST_H
#define FIX50SP2_PARAMETERSETREQUEST_H

#include "Message.h"

namespace FIX50SP2
{

  class ParameterSetRequest : public Message
  {
  public:
    ParameterSetRequest() : Message(MsgType()) {}
    ParameterSetRequest(const FIX::Message& m) : Message(m) {}
    ParameterSetRequest(const Message& m) : Message(m) {}
    ParameterSetRequest(const ParameterSetRequest&) = default;
    ParameterSetRequest(ParameterSetRequest&&) = default;
    ParameterSetRequest& operator=(const ParameterSetRequest&) = default;
    ParameterSetRequest& operator=(ParameterSetRequest&&) = default;
    static FIX::MsgType MsgType() { return FIX::MsgType("ET"); }

    ParameterSetRequest(
      const FIX::ParameterSetRequestID& aParameterSetRequestID )
    : Message(MsgType())
    {
      set(aParameterSetRequestID);
    }

    FIELD_SET(*this, FIX::ParameterSetRequestID);
    FIELD_SET(*this, FIX::ParameterSetID);
    FIELD_SET(*this, FIX::ParameterSetName);
    FIELD_SET(*this, FIX::ParameterSetType);
    FIELD_SET(*this, FIX::ParameterSetValidityStartDate);
    FIELD_SET(*this, FIX::ParameterSetValidityEndDate);
    FIELD_SET(*this, FIX::SubscriptionRequestType);
    FIELD_SET(*this, FIX::Text);
    FIELD_SET(*this, FIX::EncodedTextLen);
    FIELD_SET(*this, FIX::EncodedText);
  };

}

#endif
