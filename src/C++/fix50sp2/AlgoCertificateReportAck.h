#ifndef FIX50SP2_ALGOCERTIFICATEREPORTACK_H
#define FIX50SP2_ALGOCERTIFICATEREPORTACK_H

#include "Message.h"

namespace FIX50SP2
{

  class AlgoCertificateReportAck : public Message
  {
  public:
    AlgoCertificateReportAck() : Message(MsgType()) {}
    AlgoCertificateReportAck(const FIX::Message& m) : Message(m) {}
    AlgoCertificateReportAck(const Message& m) : Message(m) {}
    AlgoCertificateReportAck(const AlgoCertificateReportAck&) = default;
    AlgoCertificateReportAck(AlgoCertificateReportAck&&) = default;
    AlgoCertificateReportAck& operator=(const AlgoCertificateReportAck&) = default;
    AlgoCertificateReportAck& operator=(AlgoCertificateReportAck&&) = default;
    static FIX::MsgType MsgType() { return FIX::MsgType("EK"); }

    AlgoCertificateReportAck(
      const FIX::AlgoCertificateReportID& aAlgoCertificateReportID,
      const FIX::AlgoCertificateReportStatus& aAlgoCertificateReportStatus )
    : Message(MsgType())
    {
      set(aAlgoCertificateReportID);
      set(aAlgoCertificateReportStatus);
    }

    FIELD_SET(*this, FIX::AlgoCertificateReportID);
    FIELD_SET(*this, FIX::AlgoCertificateReportStatus);
    FIELD_SET(*this, FIX::AlgoCertificateReportType);
    FIELD_SET(*this, FIX::RejectText);
    FIELD_SET(*this, FIX::EncodedRejectTextLen);
    FIELD_SET(*this, FIX::EncodedRejectText);
  };

}

#endif
