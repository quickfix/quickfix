#ifndef FIX50SP2_TESTSUITEDEFINITIONREQUESTACK_H
#define FIX50SP2_TESTSUITEDEFINITIONREQUESTACK_H

#include "Message.h"

namespace FIX50SP2
{

  class TestSuiteDefinitionRequestAck : public Message
  {
  public:
    TestSuiteDefinitionRequestAck() : Message(MsgType()) {}
    TestSuiteDefinitionRequestAck(const FIX::Message& m) : Message(m) {}
    TestSuiteDefinitionRequestAck(const Message& m) : Message(m) {}
    TestSuiteDefinitionRequestAck(const TestSuiteDefinitionRequestAck&) = default;
    TestSuiteDefinitionRequestAck(TestSuiteDefinitionRequestAck&&) = default;
    TestSuiteDefinitionRequestAck& operator=(const TestSuiteDefinitionRequestAck&) = default;
    TestSuiteDefinitionRequestAck& operator=(TestSuiteDefinitionRequestAck&&) = default;
    static FIX::MsgType MsgType() { return FIX::MsgType("EM"); }

    TestSuiteDefinitionRequestAck(
      const FIX::TestSuiteRequestID& aTestSuiteRequestID,
      const FIX::TestSuiteRequestStatus& aTestSuiteRequestStatus )
    : Message(MsgType())
    {
      set(aTestSuiteRequestID);
      set(aTestSuiteRequestStatus);
    }

    FIELD_SET(*this, FIX::TestSuiteRequestID);
    FIELD_SET(*this, FIX::TestSuiteRequestStatus);
    FIELD_SET(*this, FIX::NoTestGatewayDetails);
    class NoTestGatewayDetails: public FIX::Group
    {
    public:
    NoTestGatewayDetails() : FIX::Group(3092,3093,FIX::message_order(3093,3094,3095,3096,0)) {}
      FIELD_SET(*this, FIX::TestGatewayDetailName);
      FIELD_SET(*this, FIX::TestGatewayDetailType);
      FIELD_SET(*this, FIX::TestGatewayDetailValue);
      FIELD_SET(*this, FIX::TestGatewayMarketID);
    };
    FIELD_SET(*this, FIX::RejectText);
    FIELD_SET(*this, FIX::EncodedRejectTextLen);
    FIELD_SET(*this, FIX::EncodedRejectText);
  };

}

#endif
