#ifndef PERMIT_MODELS_UNIONS_H
#define PERMIT_MODELS_UNIONS_H

#include <string>
#include <vector>

#include <permit/field.h>
#include <permit/proxy_config_secret.h>

#include "json/codec.h"

namespace permit::detail {

/// A text, or an object with the values of headers.
template <>
struct Codec<ProxyConfigSecret> {
  static ProxyConfigSecret read(const Json& json, const Where& where);
  static Json write(const ProxyConfigSecret& value);
};

/// Reads the field `where` of the object `in`, which is one text or a list of texts. One text is a
/// list with one item.
void read_texts(const ObjectReader& in, const Where& where,
                ClearableField<std::vector<std::string>>& out);

}  // namespace permit::detail

#endif  // PERMIT_MODELS_UNIONS_H
