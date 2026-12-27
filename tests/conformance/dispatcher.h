// Calls the SDK by the names of ir.json, for tests: arguments and results are JSON in the form of
// api-specs/conformance/README.md. It needs the public headers and nlohmann/json, and no test
// framework, so that any program can use it.
#ifndef PERMIT_TESTS_CONFORMANCE_DISPATCHER_H
#define PERMIT_TESTS_CONFORMANCE_DISPATCHER_H

#include <cstddef>
#include <exception>
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include <permit/permit.h>

#include "conformance/values.h"

namespace permit::test {

/// A client that a dispatcher opened. A wait for changes belongs to a service in C++, so the handle
/// keeps it for each call.
class Handle {
 public:
  explicit Handle(const Client& client, std::optional<SyncWait> wait = std::nullopt)
      : client_(client), wait_(wait) {}

  [[nodiscard]] const Client& client() const noexcept { return client_; }
  [[nodiscard]] const std::optional<SyncWait>& wait() const noexcept { return wait_; }
  /// Returns a service of facts with the wait of the handle.
  template <class Service>
  [[nodiscard]] Service waiting(Service service) const {
    return wait_ ? service.wait_for_sync(*wait_) : std::move(service);
  }
  void close() const noexcept { client_.close(); }

  friend std::ostream& operator<<(std::ostream& out, const Handle& handle) {
    return out << handle.client_;
  }

 private:
  Client client_;
  std::optional<SyncWait> wait_;
};

class Calls;

/// Every method throws UsageError for a name that it does not know, and Unsupported for a value
/// that the types of the SDK cannot hold. The methods can run in several threads at once.
class Dispatcher {
 public:
  /// The setting `log` writes the lines of the logger to standard error.
  Dispatcher();
  /// The setting `log` gives them to `logger`.
  explicit Dispatcher(Logger logger);

  /// The names, such as `users.assignRole`, and the helpers permit.filterObjects and
  /// users.getAssignedRoles.
  [[nodiscard]] std::vector<std::string> operations() const;
  /// Builds a client. Beside the settings of the wire cases: `ca_file`, and `proxy` with `url`,
  /// `user` and `password`.
  [[nodiscard]] Handle open(const nlohmann::json& options) const;
  /// Returns a changed copy. `change` has one of `scope`, `timeout_ms` and `wait_for_sync`.
  [[nodiscard]] Handle derive(const Handle& handle, const nlohmann::json& change) const;
  /// Makes one call. `printed` gets what `<<` writes for the result, and `arguments` what it writes
  /// for each argument that is a type of the SDK, also if the call throws.
  [[nodiscard]] nlohmann::json dispatch(const Handle& handle, const std::string& operation,
                                        const nlohmann::json& args, std::string* printed = nullptr,
                                        std::vector<std::string>* arguments = nullptr) const;
  /// Reads `take` items, or all, from the iterator of a list, and says whether it ended. It does
  /// not step past the last item that it was asked for.
  [[nodiscard]] std::pair<nlohmann::json, bool> iterate(const Handle& handle,
                                                        const std::string& operation,
                                                        const nlohmann::json& args,
                                                        std::optional<std::size_t> take) const;
  /// Returns `kind`, `status`, `code`, `details`, `request_id` and `message` of an exception, with
  /// null for what it does not have. `closed` says that the client was closed: a refused call or a
  /// lost connection is then of the kind `closed`.
  [[nodiscard]] nlohmann::json failure(const std::exception& error, bool closed) const;

 private:
  Logger logger_;
  std::shared_ptr<const Calls> calls_;
};

}  // namespace permit::test

#endif  // PERMIT_TESTS_CONFORMANCE_DISPATCHER_H
