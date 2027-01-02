#ifndef FIX50SP2_ALGOCERTIFICATEREQUESTACK_H
#define FIX50SP2_ALGOCERTIFICATEREQUESTACK_H

#include "Message.h"

namespace FIX50SP2
{

  class AlgoCertificateRequestAck : public Message
  {
  public:
    AlgoCertificateRequestAck() : Message(MsgType()) {}
    AlgoCertificateRequestAck(const FIX::Message& m) : Message(m) {}
    AlgoCertificateRequestAck(const Message& m) : Message(m) {}
    AlgoCertificateRequestAck(const AlgoCertificateRequestAck&) = default;
    AlgoCertificateRequestAck(AlgoCertificateRequestAck&&) = default;
    AlgoCertificateRequestAck& operator=(const AlgoCertificateRequestAck&) = default;
    AlgoCertificateRequestAck& operator=(AlgoCertificateRequestAck&&) = default;
    static FIX::MsgType MsgType() { return FIX::MsgType("EI"); }

    AlgoCertificateRequestAck(
      const FIX::AlgoCertificateRequestID& aAlgoCertificateRequestID,
      const FIX::AlgoCertificateRequestType& aAlgoCertificateRequestType,
      const FIX::AlgoCertificateRequestStatus& aAlgoCertificateRequestStatus )
    : Message(MsgType())
    {
      set(aAlgoCertificateRequestID);
      set(aAlgoCertificateRequestType);
      set(aAlgoCertificateRequestStatus);
    }

    FIELD_SET(*this, FIX::AlgoCertificateRequestID);
    FIELD_SET(*this, FIX::AlgoCertificateRequestType);
    FIELD_SET(*this, FIX::AlgoCertificateRequestStatus);
    FIELD_SET(*this, FIX::RejectText);
    FIELD_SET(*this, FIX::EncodedRejectTextLen);
    FIELD_SET(*this, FIX::EncodedRejectText);
  };

}

#endif
