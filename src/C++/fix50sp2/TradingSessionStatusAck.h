#ifndef FIX50SP2_TRADINGSESSIONSTATUSACK_H
#define FIX50SP2_TRADINGSESSIONSTATUSACK_H

#include "Message.h"

namespace FIX50SP2
{

  class TradingSessionStatusAck : public Message
  {
  public:
    TradingSessionStatusAck() : Message(MsgType()) {}
    TradingSessionStatusAck(const FIX::Message& m) : Message(m) {}
    TradingSessionStatusAck(const Message& m) : Message(m) {}
    TradingSessionStatusAck(const TradingSessionStatusAck&) = default;
    TradingSessionStatusAck(TradingSessionStatusAck&&) = default;
    TradingSessionStatusAck& operator=(const TradingSessionStatusAck&) = default;
    TradingSessionStatusAck& operator=(TradingSessionStatusAck&&) = default;
    static FIX::MsgType MsgType() { return FIX::MsgType("ES"); }

    TradingSessionStatusAck(
      const FIX::TradingSessionStatusReportID& aTradingSessionStatusReportID,
      const FIX::ReportStatus& aReportStatus )
    : Message(MsgType())
    {
      set(aTradingSessionStatusReportID);
      set(aReportStatus);
    }

    FIELD_SET(*this, FIX::TradingSessionStatusReportID);
    FIELD_SET(*this, FIX::ReportStatus);
    FIELD_SET(*this, FIX::RejectText);
    FIELD_SET(*this, FIX::EncodedRejectTextLen);
    FIELD_SET(*this, FIX::EncodedRejectText);
    FIELD_SET(*this, FIX::TransactTime);
  };

}

#endif
