#ifndef FIX50SP2_TESTACTIONREQUESTACK_H
#define FIX50SP2_TESTACTIONREQUESTACK_H

#include "Message.h"

namespace FIX50SP2
{

  class TestActionRequestAck : public Message
  {
  public:
    TestActionRequestAck() : Message(MsgType()) {}
    TestActionRequestAck(const FIX::Message& m) : Message(m) {}
    TestActionRequestAck(const Message& m) : Message(m) {}
    TestActionRequestAck(const TestActionRequestAck&) = default;
    TestActionRequestAck(TestActionRequestAck&&) = default;
    TestActionRequestAck& operator=(const TestActionRequestAck&) = default;
    TestActionRequestAck& operator=(TestActionRequestAck&&) = default;
    static FIX::MsgType MsgType() { return FIX::MsgType("EO"); }

    TestActionRequestAck(
      const FIX::TestActionRequestID& aTestActionRequestID,
      const FIX::TestSuiteRequestID& aTestSuiteRequestID,
      const FIX::TestActionRequestStatus& aTestActionRequestStatus )
    : Message(MsgType())
    {
      set(aTestActionRequestID);
      set(aTestSuiteRequestID);
      set(aTestActionRequestStatus);
    }

    FIELD_SET(*this, FIX::TestActionRequestID);
    FIELD_SET(*this, FIX::TestSuiteRequestID);
    FIELD_SET(*this, FIX::TestSuiteActivityState);
    FIELD_SET(*this, FIX::TestActionRequestStatus);
    FIELD_SET(*this, FIX::RejectText);
    FIELD_SET(*this, FIX::EncodedRejectTextLen);
    FIELD_SET(*this, FIX::EncodedRejectText);
  };

}

#endif
