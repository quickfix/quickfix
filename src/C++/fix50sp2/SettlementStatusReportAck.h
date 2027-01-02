#ifndef FIX50SP2_SETTLEMENTSTATUSREPORTACK_H
#define FIX50SP2_SETTLEMENTSTATUSREPORTACK_H

#include "Message.h"

namespace FIX50SP2
{

  class SettlementStatusReportAck : public Message
  {
  public:
    SettlementStatusReportAck() : Message(MsgType()) {}
    SettlementStatusReportAck(const FIX::Message& m) : Message(m) {}
    SettlementStatusReportAck(const Message& m) : Message(m) {}
    SettlementStatusReportAck(const SettlementStatusReportAck&) = default;
    SettlementStatusReportAck(SettlementStatusReportAck&&) = default;
    SettlementStatusReportAck& operator=(const SettlementStatusReportAck&) = default;
    SettlementStatusReportAck& operator=(SettlementStatusReportAck&&) = default;
    static FIX::MsgType MsgType() { return FIX::MsgType("EF"); }

    SettlementStatusReportAck(
      const FIX::SettlStatusReportID& aSettlStatusReportID,
      const FIX::SettlStatusReportStatus& aSettlStatusReportStatus )
    : Message(MsgType())
    {
      set(aSettlStatusReportID);
      set(aSettlStatusReportStatus);
    }

    FIELD_SET(*this, FIX::SettlStatusReportID);
    FIELD_SET(*this, FIX::SettlStatusReportStatus);
    FIELD_SET(*this, FIX::RejectText);
    FIELD_SET(*this, FIX::EncodedRejectTextLen);
    FIELD_SET(*this, FIX::EncodedRejectText);
  };

}

#endif
