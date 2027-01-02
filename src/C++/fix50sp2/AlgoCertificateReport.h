#ifndef FIX50SP2_ALGOCERTIFICATEREPORT_H
#define FIX50SP2_ALGOCERTIFICATEREPORT_H

#include "Message.h"

namespace FIX50SP2
{

  class AlgoCertificateReport : public Message
  {
  public:
    AlgoCertificateReport() : Message(MsgType()) {}
    AlgoCertificateReport(const FIX::Message& m) : Message(m) {}
    AlgoCertificateReport(const Message& m) : Message(m) {}
    AlgoCertificateReport(const AlgoCertificateReport&) = default;
    AlgoCertificateReport(AlgoCertificateReport&&) = default;
    AlgoCertificateReport& operator=(const AlgoCertificateReport&) = default;
    AlgoCertificateReport& operator=(AlgoCertificateReport&&) = default;
    static FIX::MsgType MsgType() { return FIX::MsgType("EJ"); }

    AlgoCertificateReport(
      const FIX::AlgoCertificateReportID& aAlgoCertificateReportID,
      const FIX::AlgoCertificateReportTransType& aAlgoCertificateReportTransType,
      const FIX::AlgoCertificateID& aAlgoCertificateID,
      const FIX::AlgoCertificateStatus& aAlgoCertificateStatus,
      const FIX::LastUpdateTime& aLastUpdateTime )
    : Message(MsgType())
    {
      set(aAlgoCertificateReportID);
      set(aAlgoCertificateReportTransType);
      set(aAlgoCertificateID);
      set(aAlgoCertificateStatus);
      set(aLastUpdateTime);
    }

    FIELD_SET(*this, FIX::AlgoCertificateReportID);
    FIELD_SET(*this, FIX::AlgoCertificateRequestID);
    FIELD_SET(*this, FIX::AlgoCertificateReportTransType);
    FIELD_SET(*this, FIX::AlgoCertificateReportType);
    FIELD_SET(*this, FIX::AlgoCertificateReportRefID);
    FIELD_SET(*this, FIX::AlgoCertificateID);
    FIELD_SET(*this, FIX::AlgoCertificateDesc);
    FIELD_SET(*this, FIX::AlgoCertificateStatus);
    FIELD_SET(*this, FIX::NoPartyIDs);
    class NoPartyIDs: public FIX::Group
    {
    public:
    NoPartyIDs() : FIX::Group(453,448,FIX::message_order(448,447,452,2376,802,0)) {}
      FIELD_SET(*this, FIX::PartyID);
      FIELD_SET(*this, FIX::PartyIDSource);
      FIELD_SET(*this, FIX::PartyRole);
      FIELD_SET(*this, FIX::PartyRoleQualifier);
      FIELD_SET(*this, FIX::NoPartySubIDs);
      class NoPartySubIDs: public FIX::Group
      {
      public:
      NoPartySubIDs() : FIX::Group(802,523,FIX::message_order(523,803,0)) {}
        FIELD_SET(*this, FIX::PartySubID);
        FIELD_SET(*this, FIX::PartySubIDType);
      };
    };
    FIELD_SET(*this, FIX::EffectiveTime);
    FIELD_SET(*this, FIX::ApprovalTime);
    FIELD_SET(*this, FIX::LastUpdateTime);
    FIELD_SET(*this, FIX::TransactTime);
    FIELD_SET(*this, FIX::AlgoTestDesc);
    FIELD_SET(*this, FIX::Text);
    FIELD_SET(*this, FIX::EncodedTextLen);
    FIELD_SET(*this, FIX::EncodedText);
    FIELD_SET(*this, FIX::NoStrategyParameters);
    class NoStrategyParameters: public FIX::Group
    {
    public:
    NoStrategyParameters() : FIX::Group(957,958,FIX::message_order(958,959,960,0)) {}
      FIELD_SET(*this, FIX::StrategyParameterName);
      FIELD_SET(*this, FIX::StrategyParameterType);
      FIELD_SET(*this, FIX::StrategyParameterValue);
    };
    FIELD_SET(*this, FIX::NoAlgoSystemModules);
    class NoAlgoSystemModules: public FIX::Group
    {
    public:
    NoAlgoSystemModules() : FIX::Group(3025,3026,FIX::message_order(3026,3027,3080,0)) {}
      FIELD_SET(*this, FIX::AlgoSystemModuleName);
      FIELD_SET(*this, FIX::AlgoSystemModuleVersion);
      FIELD_SET(*this, FIX::AlgoSystemModuleLastUpdateTime);
    };
    FIELD_SET(*this, FIX::NoTestScenarios);
    class NoTestScenarios: public FIX::Group
    {
    public:
    NoTestScenarios() : FIX::Group(3028,3029,FIX::message_order(3029,3030,3031,3032,3130,539,1656,1024,3033,3034,3035,3036,3049,3052,3082,0)) {}
      FIELD_SET(*this, FIX::TestScenarioID);
      FIELD_SET(*this, FIX::TestScenarioStatus);
      FIELD_SET(*this, FIX::TestScenarioStartTime);
      FIELD_SET(*this, FIX::TestScenarioEndTime);
      FIELD_SET(*this, FIX::NoTestScenarioParameters);
      class NoTestScenarioParameters: public FIX::Group
      {
      public:
      NoTestScenarioParameters() : FIX::Group(3130,3131,FIX::message_order(3131,3132,3133,0)) {}
        FIELD_SET(*this, FIX::TestScenarioParameterName);
        FIELD_SET(*this, FIX::TestScenarioParameterType);
        FIELD_SET(*this, FIX::TestScenarioParameterValue);
      };
      FIELD_SET(*this, FIX::NoNestedPartyIDs);
      class NoNestedPartyIDs: public FIX::Group
      {
      public:
      NoNestedPartyIDs() : FIX::Group(539,524,FIX::message_order(524,525,538,2384,804,0)) {}
        FIELD_SET(*this, FIX::NestedPartyID);
        FIELD_SET(*this, FIX::NestedPartyIDSource);
        FIELD_SET(*this, FIX::NestedPartyRole);
        FIELD_SET(*this, FIX::NestedPartyRoleQualifier);
        FIELD_SET(*this, FIX::NoNestedPartySubIDs);
        class NoNestedPartySubIDs: public FIX::Group
        {
        public:
        NoNestedPartySubIDs() : FIX::Group(804,545,FIX::message_order(545,805,0)) {}
          FIELD_SET(*this, FIX::NestedPartySubID);
          FIELD_SET(*this, FIX::NestedPartySubIDType);
        };
      };
      FIELD_SET(*this, FIX::NoInstrumentScopes);
      class NoInstrumentScopes: public FIX::Group
      {
      public:
      NoInstrumentScopes() : FIX::Group(1656,1535,FIX::message_order(1535,1536,1537,1538,1539,1543,1544,1545,1546,2895,1547,1548,1549,1550,1551,1552,1553,1554,1555,1616,1556,1620,1621,1557,0)) {}
        FIELD_SET(*this, FIX::InstrumentScopeOperator);
        FIELD_SET(*this, FIX::InstrumentScopeSymbol);
        FIELD_SET(*this, FIX::InstrumentScopeSymbolSfx);
        FIELD_SET(*this, FIX::InstrumentScopeSecurityID);
        FIELD_SET(*this, FIX::InstrumentScopeSecurityIDSource);
        FIELD_SET(*this, FIX::NoInstrumentScopeSecurityAltID);
        class NoInstrumentScopeSecurityAltID: public FIX::Group
        {
        public:
        NoInstrumentScopeSecurityAltID() : FIX::Group(1540,1541,FIX::message_order(1541,1542,0)) {}
          FIELD_SET(*this, FIX::InstrumentScopeSecurityAltID);
          FIELD_SET(*this, FIX::InstrumentScopeSecurityAltIDSource);
        };
        FIELD_SET(*this, FIX::InstrumentScopeProduct);
        FIELD_SET(*this, FIX::InstrumentScopeProductComplex);
        FIELD_SET(*this, FIX::InstrumentScopeSecurityGroup);
        FIELD_SET(*this, FIX::InstrumentScopeCFICode);
        FIELD_SET(*this, FIX::InstrumentScopeUPICode);
        FIELD_SET(*this, FIX::InstrumentScopeSecurityType);
        FIELD_SET(*this, FIX::InstrumentScopeSecuritySubType);
        FIELD_SET(*this, FIX::InstrumentScopeMaturityMonthYear);
        FIELD_SET(*this, FIX::InstrumentScopeMaturityTime);
        FIELD_SET(*this, FIX::InstrumentScopeRestructuringType);
        FIELD_SET(*this, FIX::InstrumentScopeSeniority);
        FIELD_SET(*this, FIX::InstrumentScopePutOrCall);
        FIELD_SET(*this, FIX::InstrumentScopeFlexibleIndicator);
        FIELD_SET(*this, FIX::InstrumentScopeCouponRate);
        FIELD_SET(*this, FIX::InstrumentScopeSecurityExchange);
        FIELD_SET(*this, FIX::InstrumentScopeSecurityDesc);
        FIELD_SET(*this, FIX::InstrumentScopeEncodedSecurityDescLen);
        FIELD_SET(*this, FIX::InstrumentScopeEncodedSecurityDesc);
        FIELD_SET(*this, FIX::InstrumentScopeSettlType);
      };
      FIELD_SET(*this, FIX::MDOriginType);
      FIELD_SET(*this, FIX::MDOriginDesc);
      FIELD_SET(*this, FIX::MDOriginTime);
      FIELD_SET(*this, FIX::TestStepGroupID);
      FIELD_SET(*this, FIX::NoTestSteps);
      class NoTestSteps: public FIX::Group
      {
      public:
      NoTestSteps() : FIX::Group(3036,3037,FIX::message_order(3037,3038,3039,3040,3041,3042,3043,3044,3045,0)) {}
        FIELD_SET(*this, FIX::TestStepID);
        FIELD_SET(*this, FIX::TestStepDesc);
        FIELD_SET(*this, FIX::TestStepStartTime);
        FIELD_SET(*this, FIX::TestStepStartOffsetPeriod);
        FIELD_SET(*this, FIX::TestStepStartOffsetUnit);
        FIELD_SET(*this, FIX::TestStepEndTime);
        FIELD_SET(*this, FIX::TestStepEndOffsetPeriod);
        FIELD_SET(*this, FIX::TestStepEndOffsetUnit);
        FIELD_SET(*this, FIX::NoTestStepParameters);
        class NoTestStepParameters: public FIX::Group
        {
        public:
        NoTestStepParameters() : FIX::Group(3045,3046,FIX::message_order(3046,3047,3048,0)) {}
          FIELD_SET(*this, FIX::TestStepParameterName);
          FIELD_SET(*this, FIX::TestStepParameterType);
          FIELD_SET(*this, FIX::TestStepParameterValue);
        };
      };
      FIELD_SET(*this, FIX::NoTestSystemModules);
      class NoTestSystemModules: public FIX::Group
      {
      public:
      NoTestSystemModules() : FIX::Group(3049,3050,FIX::message_order(3050,3051,3081,0)) {}
        FIELD_SET(*this, FIX::TestSystemModuleName);
        FIELD_SET(*this, FIX::TestSystemModuleVersion);
        FIELD_SET(*this, FIX::TestSystemModuleLastUpdateTime);
      };
      FIELD_SET(*this, FIX::NoTestMeasures);
      class NoTestMeasures: public FIX::Group
      {
      public:
      NoTestMeasures() : FIX::Group(3052,3053,FIX::message_order(3053,3054,3055,3056,3057,3058,3059,3060,3061,0)) {}
        FIELD_SET(*this, FIX::TestMeasureName);
        FIELD_SET(*this, FIX::TestMeasureDesc);
        FIELD_SET(*this, FIX::TestMeasureType);
        FIELD_SET(*this, FIX::TestMeasurePrecision);
        FIELD_SET(*this, FIX::TestMeasureResult);
        FIELD_SET(*this, FIX::TestThresholdType);
        FIELD_SET(*this, FIX::TestWarningLevelValue);
        FIELD_SET(*this, FIX::TestFailLevelValue);
        FIELD_SET(*this, FIX::TestPeakLevelValue);
      };
      FIELD_SET(*this, FIX::NoTestOrders);
      class NoTestOrders: public FIX::Group
      {
      public:
      NoTestOrders() : FIX::Group(3082,3083,FIX::message_order(3083,3084,3085,3086,3087,3088,3089,3090,3091,0)) {}
        FIELD_SET(*this, FIX::TestOrderID);
        FIELD_SET(*this, FIX::TestOrderSymbol);
        FIELD_SET(*this, FIX::TestOrderSecurityID);
        FIELD_SET(*this, FIX::TestOrderSecurityIDSource);
        FIELD_SET(*this, FIX::TestOrderPrice);
        FIELD_SET(*this, FIX::TestOrderPriceType);
        FIELD_SET(*this, FIX::TestOrderQty);
        FIELD_SET(*this, FIX::TestOrderOffsetPeriod);
        FIELD_SET(*this, FIX::TestOrderOffsetUnit);
      };
    };
    FIELD_SET(*this, FIX::TestSuiteStatus);
  };

}

#endif
