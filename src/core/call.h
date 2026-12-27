#ifndef PERMIT_CORE_CALL_H
#define PERMIT_CORE_CALL_H

#include <chrono>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <permit/json.h>
#include <permit/secret.h>

#include "core/route.h"

namespace permit::detail {

/// The query of a URL, in the order of the calls. A value that is not set is left out.
///
/// The methods throw std::invalid_argument with the operation and the name of the parameter.
class Query {
 public:
  explicit Query(std::string_view operation) : operation_(operation) {}

  /// Adds a text as it is. Only for a parameter where a blank text means something, such as the
  /// role of the users without a role.
  Query& add(std::string_view name, const std::optional<std::string>& value);
  /// Adds a filter: a key, an ID, a text to search for or the value of an enum. Refuses a blank
  /// one: a caller whose lookup found nothing must not get everything.
  Query& add_key(std::string_view name, const std::optional<std::string>& value);
  /// Adds the parameter once for each key. Refuses a blank one and an empty list, for the same
  /// reason.
  Query& add_keys(std::string_view name, const std::optional<std::vector<std::string>>& values);
  Query& add_number(std::string_view name, const std::optional<std::int64_t>& value);
  /// Adds `name=true`, or nothing for false, which is the default of every flag of the API.
  Query& add_flag(std::string_view name, bool value);
  /// Adds `attr_<name>=<value>` for each attribute. Refuses a blank name, a list, an object and
  /// null.
  Query& add_attributes(const JsonObject& attributes);

  [[nodiscard]] const std::vector<std::pair<std::string, std::string>>& items() const noexcept {
    return items_;
  }

 private:
  std::string_view operation_;
  std::vector<std::pair<std::string, std::string>> items_{};
};

/// What a service asks the Caller to send. It is plain data. send() checks the keys.
struct Call {
  enum class Target {
    /// The API. `keys` has a key for every placeholder.
    api,
    /// The API. The scope of the client fills {proj_id} and {env_id}, `keys` the others.
    api_in_scope,
    /// As api_in_scope, or the PDP if the client sends facts through it.
    fact,
    pdp
  };

  static Call to_api(const Route& route, std::initializer_list<std::string_view> keys = {});
  static Call in_scope(const Route& route, std::initializer_list<std::string_view> keys = {});
  static Call fact(const Route& route, std::initializer_list<std::string_view> keys = {});
  static Call to_pdp(const Route& route);

  Route route;
  Target target;
  std::vector<std::string> keys;
  Query query{route.operation};
  std::optional<Json> body{};
  std::vector<std::pair<std::string, std::string>> headers{};
  /// Sent in place of the API key, as `Authorization: Bearer`.
  std::optional<Secret> bearer{};
  /// Other texts that must not show in an error of this call, of any length.
  std::vector<Secret> secrets{};
  /// Texts that can be secrets, such as the values of headers. Those under 8 characters stay.
  std::vector<std::string> possible_secrets{};
  /// How long the server itself may wait. It is added to the time limit.
  std::chrono::milliseconds server_wait{0};
};

/// The query text of an attribute filter: as the API stores the same value. Throws std::logic_error
/// for a list, an object and null.
std::string filter_text(const Json& value);

/// Returns a time that is not negative in seconds, as the servers read it: `1.5` for 1500 ms, and
/// `2` for 2000 ms.
std::string seconds_text(std::chrono::milliseconds time);

}  // namespace permit::detail

#endif  // PERMIT_CORE_CALL_H
