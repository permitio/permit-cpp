#ifndef PERMIT_CORE_URL_H
#define PERMIT_CORE_URL_H

#include <string>
#include <string_view>
#include <vector>

#include "core/call.h"
#include "core/route.h"

namespace permit::detail {

/// Which keys fit into one segment of a path.
enum class KeyRule {
  /// The API reads each encoded character as a part of the key.
  api,
  /// Also refuses `\`, `?`, `#`, a percent escape and a semicolon at the end, which another server
  /// can read as the end of the key. For the PDP, and for the keys of a scope.
  strict
};

/// Throws std::invalid_argument for a key that is not one segment of a path. `name` is the start of
/// the text, such as `get_user: user_id`. The text never has the key.
void require_key(std::string_view name, std::string_view key, KeyRule rule);

/// The placeholders of a path that get their key from the scope or the caller, in order.
std::vector<std::string_view> placeholders(std::string_view path);

/// Encodes each byte except letters, digits and - . _ ~
std::string percent_encode(std::string_view text);

/// Fills the placeholders. Throws std::invalid_argument for a key that is not one path segment, and
/// std::logic_error for a wrong number of keys.
std::string expand(const Route& route, std::string_view path, const std::vector<std::string>& keys,
                   bool through_pdp);

/// Returns such as `page=1&search=a%20b`, or nothing for an empty query.
std::string query_text(const Query& query);

}  // namespace permit::detail

#endif  // PERMIT_CORE_URL_H
