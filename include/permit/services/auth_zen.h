#ifndef PERMIT_SERVICES_AUTH_ZEN_H
#define PERMIT_SERVICES_AUTH_ZEN_H

#include <memory>
#include <utility>

#include <permit/json.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The AuthZEN Authorization API of the PDP, for an application that already uses its terms.
/// Client::check and the other checks ask the same PDP.
///
/// Every request sends the context of the client. None sends its default tenant: set
/// AuthZenResource::tenant.
///
/// The searches read every page and return all results. One timeout covers all pages.
class AuthZenService {
 private:
  friend class Client;
  AuthZenService(std::shared_ptr<const detail::Caller> api, JsonObject context)
      : api_(std::move(api)), context_(std::move(context)) {}

  std::shared_ptr<const detail::Caller> api_;
  /// The context of the client, for every request.
  JsonObject context_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_AUTH_ZEN_H
