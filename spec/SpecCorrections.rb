# Corrections to the specs built from the FIX Repository. Make them here and not
# in the FIX*.xml files, which generate_spec.rb overwrites.
#
# Each change lists the value in the repository and the value to use instead.
# The generator stops if the repository has another value, because then the
# correction may no longer be needed.
module SpecCorrections
  MATCH_TYPE = "FIX 5.0 uses these names for other values than later versions do"
  YIELD_TYPE = "FIX 5.0 and later use YIELD_VALUE_OF32NDS for VALUE1_32"
  LONG_VALUES = "Some values are longer than one character"
  TRAILING_SPACE = "The value has a trailing space"

  CHANGES = [
    { spec: "FIX41", field: "166", type: ["CHAR", "STRING"], reason: LONG_VALUES },
    { spec: "FIX41", field: "167", type: ["CHAR", "STRING"], reason: LONG_VALUES },
    { spec: "FIX42", field: "297", name: ["QuoteAckStatus", "QuoteStatus"],
      reason: "FIX 5.0 SP2 uses QuoteAckStatus for field 1865, and later versions call 297 QuoteStatus" },
    { spec: "FIX43", field: "235", value: "VALUE1/32",
      description: ["YIELD_VALUE_OF32NDS", "FIX4n_YIELD_VALUE_OF32NDS"], reason: YIELD_TYPE },
    { spec: "FIX44", field: "235", value: "VALUE1/32",
      description: ["YIELD_VALUE_OF132", "FIX4n_YIELD_VALUE_OF32NDS"], reason: YIELD_TYPE },
    { spec: "FIX44", field: "139", type: ["CHAR", "STRING"], reason: LONG_VALUES },
    { spec: "FIX44", field: "532", type: ["CHAR", "STRING"], reason: LONG_VALUES },
    { spec: "FIX50", field: "276", value: "f ", enum: ["f ", "f"], reason: TRAILING_SPACE },
    { spec: "FIX50SP1", field: "276", value: "f ", enum: ["f ", "f"], reason: TRAILING_SPACE },
    { spec: "FIXT11", field: "1128", addValue: { "enum" => "9", "description" => "FIX50_SP2" },
      reason: "The repository does not list FIX 5.0 SP2 as an application version of FIXT 1.1" }
  ] + {
    "60" => "ONE_PARTY_PRIVATELY_NEGOTIATED_TRADE_REPORT",
    "61" => "TWO_PARTY_PRIVATELY_NEGOTIATED_TRADE_REPORT",
    "62" => "CONTINUOUS_AUTO_MATCH",
    "63" => "CROSS_AUCTION",
    "64" => "COUNTER_ORDER_SELECTION",
    "65" => "CALL_AUCTION"
  }.map { |value, description|
    { spec: "FIX50", field: "574", value: value, description: [description, "FIX50ONLY_" + description], reason: MATCH_TYPE }
  }

  def self.apply(spec, fixElement)
    CHANGES.select { |change| change[:spec] == spec }.each { |change|
      field = find(change, fixElement, "fields/field[@number = '#{change[:field]}']")
      if (change[:addValue])
        addValue(change, field)
      elsif (change[:value])
        value = find(change, field, "value[@enum = '#{change[:value]}']")
        replace(change, value, "enum", change[:enum]) if change[:enum]
        replace(change, value, "description", change[:description]) if change[:description]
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
