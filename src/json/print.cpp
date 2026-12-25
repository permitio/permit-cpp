#include "json/print.h"

#include <utility>

#include "json/text.h"

namespace permit::detail {

void print(std::string& out, const std::string& value) { out += one_line(value); }
void print(std::string& out, const Secret& /*value*/) { out += redacted; }
void print(std::string& out, bool value) { out += value ? "true" : "false"; }
void print(std::string& out, std::int64_t value) { out += std::to_string(value); }
void print(std::string& out, const Json& value) {
  switch (value.type()) {
    case Json::Type::null:
      out += "null";
      break;
    case Json::Type::boolean:
      print(out, value.as_bool());
      break;
    case Json::Type::number:
      out += value.number_text();
      break;
    case Json::Type::string:
      print(out, value.as_string());
      break;
    case Json::Type::array:
      print_any(out, value.as_array());
      break;
    case Json::Type::object:
      print_any(out, value.as_object());
      break;
  }
}

std::string ModelText::finish() {
  text_ += '}';
  return std::move(text_);
}

void ModelText::start(std::string_view name) {
  if (has_fields_) text_ += ", ";
  has_fields_ = true;
  text_.append(name).append("=");
}

ModelText& ModelText::add_null(std::string_view name) {
  start(name);
  text_ += "null";
  return *this;
}

}  // namespace permit::detail
