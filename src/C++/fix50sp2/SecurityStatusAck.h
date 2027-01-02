#ifndef FIX50SP2_SECURITYSTATUSACK_H
#define FIX50SP2_SECURITYSTATUSACK_H

#include "Message.h"

namespace FIX50SP2
{

  class SecurityStatusAck : public Message
  {
  public:
    SecurityStatusAck() : Message(MsgType()) {}
    SecurityStatusAck(const FIX::Message& m) : Message(m) {}
    SecurityStatusAck(const Message& m) : Message(m) {}
    SecurityStatusAck(const SecurityStatusAck&) = default;
    SecurityStatusAck(SecurityStatusAck&&) = default;
    SecurityStatusAck& operator=(const SecurityStatusAck&) = default;
    SecurityStatusAck& operator=(SecurityStatusAck&&) = default;
    static FIX::MsgType MsgType() { return FIX::MsgType("ER"); }

    SecurityStatusAck(
      const FIX::SecurityStatusReportID& aSecurityStatusReportID,
      const FIX::ReportStatus& aReportStatus )
    : Message(MsgType())
    {
      set(aSecurityStatusReportID);
      set(aReportStatus);
    }

    FIELD_SET(*this, FIX::SecurityStatusReportID);
    FIELD_SET(*this, FIX::ReportStatus);
    FIELD_SET(*this, FIX::RejectText);
    FIELD_SET(*this, FIX::EncodedRejectTextLen);
    FIELD_SET(*this, FIX::EncodedRejectText);
    FIELD_SET(*this, FIX::TransactTime);
  };

}

#endif
