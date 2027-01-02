#ifndef FIX50SP2_SETTLEMENTSTATUSREQUESTACK_H
#define FIX50SP2_SETTLEMENTSTATUSREQUESTACK_H

#include "Message.h"

namespace FIX50SP2
{

  class SettlementStatusRequestAck : public Message
  {
  public:
    SettlementStatusRequestAck() : Message(MsgType()) {}
    SettlementStatusRequestAck(const FIX::Message& m) : Message(m) {}
    SettlementStatusRequestAck(const Message& m) : Message(m) {}
    SettlementStatusRequestAck(const SettlementStatusRequestAck&) = default;
    SettlementStatusRequestAck(SettlementStatusRequestAck&&) = default;
    SettlementStatusRequestAck& operator=(const SettlementStatusRequestAck&) = default;
    SettlementStatusRequestAck& operator=(SettlementStatusRequestAck&&) = default;
    static FIX::MsgType MsgType() { return FIX::MsgType("ED"); }

    SettlementStatusRequestAck(
      const FIX::SettlStatusRequestID& aSettlStatusRequestID,
      const FIX::SettlStatusRequestStatus& aSettlStatusRequestStatus )
    : Message(MsgType())
    {
      set(aSettlStatusRequestID);
      set(aSettlStatusRequestStatus);
    }

    FIELD_SET(*this, FIX::SettlStatusRequestID);
    FIELD_SET(*this, FIX::SettlStatusRequestStatus);
    FIELD_SET(*this, FIX::RejectText);
    FIELD_SET(*this, FIX::EncodedRejectTextLen);
    FIELD_SET(*this, FIX::EncodedRejectText);
  };

}

#endif
