// What the file of each service uses to add its methods to the dispatcher.
#ifndef PERMIT_TESTS_CONFORMANCE_CALLS_H
#define PERMIT_TESTS_CONFORMANCE_CALLS_H

#include <chrono>
#include <cstddef>
#include <functional>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "conformance/dispatcher.h"
#include "conformance/values.h"

namespace permit::test {

/// The result of a call, as JSON and as `<<` prints it.
struct Result {
  nlohmann::json json;
  std::string printed;
};

/// The `args` of one call. The dispatcher calls require_all_read after the call, also if it threw,
/// so a filter that a service forgot is an error and not silence.
class Arguments {
 public:
  explicit Arguments(nlohmann::json args);

  /// A key of the path. Unsupported("typed") for null.
  [[nodiscard]] std::string path(const char* name);
  /// The whole body: a model, or the list of a bulk call.
  template <class T>
  [[nodiscard]] T body() {
    return shown<T>(find("body"), "body");
  }
  /// One argument in the body. A point in the key leads into an object, such as `action.name`.
  template <class T>
  [[nodiscard]] T body(std::string_view key) {
    return shown<T>(find_in_body(key), key);
  }
  /// One argument in the body that can be left out. Without it in the case, `out` keeps its value.
  template <class T>
  void body(std::string_view key, T& out) {
    if (const nlohmann::json* value = find_in_body(key)) out = shown<T>(value, key);
  }
  template <class T>
  void body(std::string_view key, std::optional<T>& out) {
    if (const nlohmann::json* value = find_in_body(key)) out = shown<T>(value, key);
  }
  /// The credential of a call that does not use the API key.
  [[nodiscard]] Secret token();

  /// A filter, or an argument such as `wait`. Without it in the case, `out` keeps its value.
  template <class T>
  void query(const char* name, std::optional<T>& out) {
    if (const nlohmann::json* value = find("query", name)) out = read<T>(value, name);
  }
  void query(const char* name, bool& out);
  /// A number of seconds.
  [[nodiscard]] std::optional<std::chrono::milliseconds> wait();
  /// Every `attr_` filter.
  void attributes(JsonObject& out);
  /// `page` and `per_page`.
  template <class Options>
  void paging(Options& options) {
    if (const std::optional<int> page = number("page")) options.page = *page;
    if (const std::optional<int> per_page = number("per_page")) options.per_page = per_page;
  }

  /// Throws UsageError for a name in `args` that the call did not read. If an argument could not be
  /// read, the call never came to the others, so it does nothing then.
  void require_all_read() const;
  [[nodiscard]] const std::vector<std::string>& shown() const noexcept { return shown_; }

 private:
  using Pointer = nlohmann::json::json_pointer;

  /// Reads a value. `name` is for the error if the case does not have it.
  template <class T>
  [[nodiscard]] T read(const nlohmann::json* value, std::string_view name) {
    is_broken_ = true;
    if (value == nullptr) refuse_missing(name);
    T result = Argument<T>::read(*value);
    is_broken_ = false;
    return result;
  }
  template <class T>
  [[nodiscard]] T shown(const nlohmann::json* value, std::string_view name) {
    T result = read<T>(value, name);
    shown_.push_back(printed(result));
    return result;
  }
  [[noreturn]] static void refuse_missing(std::string_view name);
  /// These return null if the case does not have the value.
  [[nodiscard]] const nlohmann::json* find(const char* part, const char* name = nullptr);
  [[nodiscard]] const nlohmann::json* find_in_body(std::string_view key);
  [[nodiscard]] const nlohmann::json* find(const Pointer& place);
  [[nodiscard]] std::optional<int> number(const char* name);
  void require_read(const nlohmann::json& value, const Pointer& place) const;

  nlohmann::json args_;
  std::set<std::string> read_{};
  std::vector<std::string> shown_{};
  bool is_broken_ = false;
};

/// The operations of all services by name.
class Calls {
 public:
  using Once = std::function<Result(const Handle&, Arguments&)>;
  using Take = std::function<std::pair<nlohmann::json, bool>(const Handle&, Arguments&,
                                                             std::optional<std::size_t>)>;
  struct Call {
    Once once;
    Take take{};  // for a method with an iterator
  };

  /// `call` returns the result of the SDK, or nothing.
  template <class F>
  void add(const std::string& name, F call) {
    calls_[name] = Call{once(std::move(call))};
  }
  /// `list` returns a Page, `all_pages` the Paged of the same options.
  template <class List, class All>
  void add_list(const std::string& name, List list, All all_pages) {
    calls_[name] = Call{once(std::move(list)), take(std::move(all_pages))};
  }
  [[nodiscard]] const std::map<std::string, Call>& all() const noexcept { return calls_; }

 private:
  template <class F>
  static Once once(F call) {
    return [call = std::move(call)](const Handle& handle, Arguments& args) -> Result {
      if constexpr (std::is_void_v<decltype(call(handle, args))>) {
        call(handle, args);
        return {nullptr, ""};
      } else {
        const auto value = call(handle, args);
        return {Returned<std::decay_t<decltype(value)>>::write(value), printed(value)};
      }
    };
  }
  template <class F>
  static Take take(F call) {
    return [call = std::move(call)](const Handle& handle, Arguments& args,
                                    std::optional<std::size_t> most) {
      const auto items = call(handle, args);
      nlohmann::json found = nlohmann::json::array();
      if (most && *most == 0) return std::pair{found, false};
      auto item = items.begin();
      while (item != items.end()) {
        found.push_back(Returned<std::decay_t<decltype(*item)>>::write(*item));
        if (most && found.size() == *most) return std::pair{found, false};
        ++item;
      }
      return std::pair{found, true};
    };
  }

  std::map<std::string, Call> calls_{};
};

/// Adds the methods of all services.
void add_all(Calls& calls);

// One function in the file of each service.
void add_access_requests(Calls& calls);
void add_api_keys(Calls& calls);
void add_audit_logs(Calls& calls);
void add_auth_zen(Calls& calls);
void add_condition_set_rules(Calls& calls);
void add_condition_sets(Calls& calls);
void add_elements(Calls& calls);
void add_elements_configs(Calls& calls);
void add_environments(Calls& calls);
void add_groups(Calls& calls);
void add_pdps(Calls& calls);
void add_permit(Calls& calls);
void add_policy_guards(Calls& calls);
void add_projects(Calls& calls);
void add_proxy_configs(Calls& calls);
void add_relationship_tuples(Calls& calls);
void add_resource_action_groups(Calls& calls);
void add_resource_actions(Calls& calls);
void add_resource_attributes(Calls& calls);
void add_resource_instances(Calls& calls);
void add_resource_relations(Calls& calls);
void add_resource_roles(Calls& calls);
void add_resources(Calls& calls);
void add_role_assignments(Calls& calls);
void add_roles(Calls& calls);
void add_tenants(Calls& calls);
void add_user_attributes(Calls& calls);
void add_user_invites(Calls& calls);
void add_users(Calls& calls);

}  // namespace permit::test

#endif  // PERMIT_TESTS_CONFORMANCE_CALLS_H
