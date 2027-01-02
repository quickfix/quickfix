#ifndef FIX50SP2_PARAMETERSETREPORTACK_H
#define FIX50SP2_PARAMETERSETREPORTACK_H

#include "Message.h"

namespace FIX50SP2
{

  class ParameterSetReportAck : public Message
  {
  public:
    ParameterSetReportAck() : Message(MsgType()) {}
    ParameterSetReportAck(const FIX::Message& m) : Message(m) {}
    ParameterSetReportAck(const Message& m) : Message(m) {}
    ParameterSetReportAck(const ParameterSetReportAck&) = default;
    ParameterSetReportAck(ParameterSetReportAck&&) = default;
    ParameterSetReportAck& operator=(const ParameterSetReportAck&) = default;
    ParameterSetReportAck& operator=(ParameterSetReportAck&&) = default;
    static FIX::MsgType MsgType() { return FIX::MsgType("EW"); }

    ParameterSetReportAck(
      const FIX::ParameterSetReportID& aParameterSetReportID,
      const FIX::ReportStatus& aReportStatus )
    : Message(MsgType())
    {
      set(aParameterSetReportID);
      set(aReportStatus);
    }

    FIELD_SET(*this, FIX::ParameterSetReportID);
    FIELD_SET(*this, FIX::ParameterSetID);
    FIELD_SET(*this, FIX::ParameterSetName);
    FIELD_SET(*this, FIX::ReportStatus);
    FIELD_SET(*this, FIX::RejectText);
    FIELD_SET(*this, FIX::EncodedRejectTextLen);
    FIELD_SET(*this, FIX::EncodedRejectText);
  };

}

#endif
