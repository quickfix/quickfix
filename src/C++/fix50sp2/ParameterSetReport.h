#ifndef FIX50SP2_PARAMETERSETREPORT_H
#define FIX50SP2_PARAMETERSETREPORT_H

#include "Message.h"

namespace FIX50SP2
{

  class ParameterSetReport : public Message
  {
  public:
    ParameterSetReport() : Message(MsgType()) {}
    ParameterSetReport(const FIX::Message& m) : Message(m) {}
    ParameterSetReport(const Message& m) : Message(m) {}
    ParameterSetReport(const ParameterSetReport&) = default;
    ParameterSetReport(ParameterSetReport&&) = default;
    ParameterSetReport& operator=(const ParameterSetReport&) = default;
    ParameterSetReport& operator=(ParameterSetReport&&) = default;
    static FIX::MsgType MsgType() { return FIX::MsgType("EV"); }

    ParameterSetReport(
      const FIX::ParameterSetReportID& aParameterSetReportID )
    : Message(MsgType())
    {
      set(aParameterSetReportID);
    }

    FIELD_SET(*this, FIX::ParameterSetReportID);
    FIELD_SET(*this, FIX::ParameterSetRequestID);
    FIELD_SET(*this, FIX::ParameterSetID);
    FIELD_SET(*this, FIX::ParameterSetName);
    FIELD_SET(*this, FIX::ParameterSetDesc);
    FIELD_SET(*this, FIX::ParameterSetType);
    FIELD_SET(*this, FIX::ParameterSetValidityStartDate);
    FIELD_SET(*this, FIX::ParameterSetValidityEndDate);
    FIELD_SET(*this, FIX::NoParameters);
    class NoParameters: public FIX::Group
    {
    public:
    NoParameters() : FIX::Group(3158,3159,FIX::message_order(3159,3164,3160,3171,3161,3162,3163,3156,1324,0)) {}
      FIELD_SET(*this, FIX::ParameterName);
      FIELD_SET(*this, FIX::ParameterDesc);
      FIELD_SET(*this, FIX::ParameterType);
      FIELD_SET(*this, FIX::ParameterTagID);
      FIELD_SET(*this, FIX::StrategyIndicator);
      FIELD_SET(*this, FIX::ParameterMinimumValue);
      FIELD_SET(*this, FIX::ParameterMaximumValue);
      FIELD_SET(*this, FIX::NoParameterValues);
      class NoParameterValues: public FIX::Group
      {
      public:
      NoParameterValues() : FIX::Group(3156,3157,FIX::message_order(3157,3170,0)) {}
        FIELD_SET(*this, FIX::ParameterValue);
        FIELD_SET(*this, FIX::ParameterValueUpdateAction);
      };
      FIELD_SET(*this, FIX::ListUpdateAction);
    };
    FIELD_SET(*this, FIX::TotNumItems);
    FIELD_SET(*this, FIX::ItemNumber);
    FIELD_SET(*this, FIX::TransactTime);
    FIELD_SET(*this, FIX::Text);
    FIELD_SET(*this, FIX::EncodedTextLen);
    FIELD_SET(*this, FIX::EncodedText);
  };

}

#endif
