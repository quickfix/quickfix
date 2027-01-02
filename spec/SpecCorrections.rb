# Corrections to the specs built from the FIX Repository. Make them here and not
# in the FIX*.xml files, which generate_spec.rb overwrites.
#
# Each change lists the value in the repository and the value to use instead.
# The generator stops if the repository has another value, because then the
# correction may no longer be needed.
module SpecCorrections
  LONG_VALUES = "Some values are longer than one character"
  TRADE_TYPE = "FIX 5.0 SP2 uses TradeType for field 3006, and later versions call 418 BidTradeType"
  TRAILING_SPACE = "The value has a trailing space"

  CHANGES = [
    { spec: "FIX41", field: "166", type: ["CHAR", "STRING"], reason: LONG_VALUES },
    { spec: "FIX41", field: "167", type: ["CHAR", "STRING"], reason: LONG_VALUES },
    { spec: "FIX42", field: "297", name: ["QuoteAckStatus", "QuoteStatus"],
      reason: "FIX 5.0 SP2 uses QuoteAckStatus for field 1865, and later versions call 297 QuoteStatus" },
    { spec: "FIX42", field: "418", name: ["TradeType", "BidTradeType"], reason: TRADE_TYPE },
    { spec: "FIX43", field: "418", name: ["TradeType", "BidTradeType"], reason: TRADE_TYPE },
    { spec: "FIX44", field: "139", type: ["CHAR", "STRING"], reason: LONG_VALUES },
    { spec: "FIX44", field: "532", type: ["CHAR", "STRING"], reason: LONG_VALUES },
    { spec: "FIX50", field: "276", value: "f ", enum: ["f ", "f"], reason: TRAILING_SPACE },
    { spec: "FIX50SP1", field: "276", value: "f ", enum: ["f ", "f"], reason: TRAILING_SPACE },
    { spec: "FIXT11", field: "1128", addValue: { "enum" => "9", "description" => "FIX50_SP2" },
      reason: "The repository does not list FIX 5.0 SP2 as an application version of FIXT 1.1" },
    { spec: "FIXT11", field: "1128", addValue: { "enum" => "10", "description" => "FIX_LATEST" },
      reason: "The repository does not list FIX Latest as an application version of FIXT 1.1" }
  ]

  def self.apply(spec, fixElement)
    CHANGES.select { |change| change[:spec] == spec }.each { |change|
      field = find(change, fixElement, "fields/field[@number = '#{change[:field]}']")
      if (change[:addValue])
        addValue(change, field)
      elsif (change[:value])
        value = find(change, field, "value[@enum = '#{change[:value]}']")
        replace(change, value, "enum", change[:enum])
      elsif (change[:name])
        replace(change, field, "name", change[:name])
        REXML::XPath.each(fixElement, "//*[self::field or self::group][@name = '#{change[:name][0]}']") { |reference|
          reference.attributes["name"] = change[:name][1]
        }
      else
        replace(change, field, "type", change[:type])
      end
    }
  end

  def self.find(change, parent, path)
    REXML::XPath.first(parent, path) or stop(change, "#{path} was not found")
  end

  def self.addValue(change, field)
    enum = change[:addValue]["enum"]
    stop(change, "value #{enum} already exists") if REXML::XPath.first(field, "value[@enum = '#{enum}']")
    field.add_element("value", change[:addValue])
  end

  def self.replace(change, element, attribute, values)
    current = element.attributes[attribute]
    stop(change, "#{attribute} is '#{current}' and not '#{values[0]}'") if current != values[0]
    element.attributes[attribute] = values[1]
  end

  def self.stop(change, problem)
    raise "Correction of field #{change[:field]} in #{change[:spec]} does not apply: #{problem}. " +
          "It was made because: #{change[:reason]}."
  end
end
