# A C++ constant can only have one value, so a field or value name must mean the
# same in every spec. Stops the generator when it does not, because one of the
# meanings would otherwise be lost without notice.
module NameClash
  # Values that changed between FIX versions, or that a spec lists twice. The
  # constant has the value that was read last.
  KNOWN = [
    "BenchmarkCurveName_EURIBOR",
    "PartyRole_GIVEUP_CLEARING_FIRM",
    "TradeReportTransType_CANCEL",
    "TradeReportTransType_NEW",
    "TradeReportTransType_REPLACE",
    "YieldType_YIELD_VALUE_OF32NDS"
  ]

  def self.check(name, oldValue, newValue)
    return if oldValue == nil || oldValue == newValue || KNOWN.include?(name)
    raise "#{name} is both #{oldValue} and #{newValue}. Rename one of them in the spec."
  end
end
