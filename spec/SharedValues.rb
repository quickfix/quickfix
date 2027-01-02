# The FIX Repository can list the values of a field once and let other fields
# refer to that list with enumDatatype. Copies the list to those fields, unless
# a value that is not in the list can be valid.
class SharedValues
  # MsgType can be user defined, and RefMsgType is also used to reject message
  # types that are unknown.
  OPEN_LISTS = ["35"]

  # A version can lack a mark that another version has, so look at all of them.
  def initialize(fixElements)
    marked = fixElements.flat_map { |fixElement|
      fixElement.get_elements("fields/field[@unionDataType]").map { |field| field.attributes["id"] }
    }
    @open = (marked + OPEN_LISTS).uniq
  end

  def apply(inputFixElement, outputFixElement)
    outputFields = Hash.new
    outputFixElement.each_element("fields/field") { |field| outputFields[field.attributes["number"]] = field }

    inputFixElement.each_element("fields/field[@enumDatatype]") { |inputField|
      number = inputField.attributes["id"]
      list = inputField.attributes["enumDatatype"]
      field = outputFields.fetch(number)
      next if @open.include?(number) || @open.include?(list) || field.has_elements?
      outputFields.fetch(list).each_element("value") { |value| field.add_element("value", value.attributes) }
    }
  end
end
