# A C++ constant can only have one value, so a field or value name must mean the
# same in every spec. Stops the generator when it does not, because one of the
# meanings would otherwise be lost without notice.
module NameClash
  # Values that changed between FIX versions, or that a spec lists twice. The
  # constant has the value that was read last.
  KNOWN = [
    "BenchmarkCurveName_EURIBOR",
    "DerivativeInstrumentPartyRole_GIVEUP_CLEARING_FIRM",
    "InstrumentPartyRole_GIVEUP_CLEARING_FIRM",
    "LegBenchmarkCurveName_EURIBOR",
    "Nested2PartyRole_GIVEUP_CLEARING_FIRM",
    "Nested3PartyRole_GIVEUP_CLEARING_FIRM",
    "Nested4PartyRole_GIVEUP_CLEARING_FIRM",
    "NestedPartyRole_GIVEUP_CLEARING_FIRM",
    "PartyRole_GIVEUP_CLEARING_FIRM",
    "RootPartyRole_GIVEUP_CLEARING_FIRM",
    "SettlPartyRole_GIVEUP_CLEARING_FIRM",
    "TradeReportTransType_CANCEL",
    "TradeReportTransType_NEW",
    "TradeReportTransType_REPLACE",
    "TrdRepPartyRole_GIVEUP_CLEARING_FIRM",
    "YieldType_YIELD_VALUE_OF32NDS"
  ]

  # C++ names for older values whose FIX name belongs to another value in later
  # versions. The specs keep the FIX name.
  CONSTANT_NAMES = {
    ["MatchType", "60"] => "FIX50ONLY_ONE_PARTY_PRIVATELY_NEGOTIATED_TRADE_REPORT",
    ["MatchType", "61"] => "FIX50ONLY_TWO_PARTY_PRIVATELY_NEGOTIATED_TRADE_REPORT",
    ["MatchType", "62"] => "FIX50ONLY_CONTINUOUS_AUTO_MATCH",
    ["MatchType", "63"] => "FIX50ONLY_CROSS_AUCTION",
    ["MatchType", "64"] => "FIX50ONLY_COUNTER_ORDER_SELECTION",
    ["MatchType", "65"] => "FIX50ONLY_CALL_AUCTION",
    ["YieldType", "VALUE1/32"] => "FIX4n_YIELD_VALUE_OF32NDS"
  }

  def self.constantName(name, enum, description)
    CONSTANT_NAMES.fetch([name, enum], description)
  end

  def self.check(name, oldValue, newValue)
    return if oldValue == nil || oldValue == newValue || KNOWN.include?(name)
    raise "#{name} is both #{oldValue} and #{newValue}. Rename one of them."
  end
end
