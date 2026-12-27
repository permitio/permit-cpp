#include "models/unions.h"

#include <map>
#include <optional>

namespace permit::detail {

ProxyConfigSecret Codec<ProxyConfigSecret>::read(const Json& json, const Where& where) {
  switch (json.type()) {
    case Json::Type::string:
      return ProxyConfigSecret::stored(json.as_string());
    case Json::Type::object:
      return ProxyConfigSecret::headers(
          Codec<std::map<std::string, std::string>>::read(json, where));
    default:
      refuse(where, "must be a text or an object");
  }
}

Json Codec<ProxyConfigSecret>::write(const ProxyConfigSecret& value) {
  if (value.text()) return value.text()->reveal();
  using Headers = std::map<std::string, Secret>;
  return Codec<Headers>::write(value.header_values().value_or(Headers{}));
}

void read_texts(const ObjectReader& in, const Where& where,
                ClearableField<std::vector<std::string>>& out) {
  std::optional<Json> json;
  in.optional(where.field, json);
  if (!json) return;
  if (json->type() == Json::Type::string) {
    out = std::vector<std::string>{json->as_string()};
  } else {
    out = Codec<std::vector<std::string>>::read(*json, where);
  }
}

}  // namespace permit::detail
