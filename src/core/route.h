#ifndef PERMIT_CORE_ROUTE_H
#define PERMIT_CORE_ROUTE_H

#include <string_view>

namespace permit::detail {

/// When a request may be sent again.
enum class Resend {
  never,
  /// After status 429, because the server did not do the work.
  if_refused,
  /// Also after 500, 502, 503, 504 and a lost connection. After such a failure also after 409.
  if_failed,
  /// As if_failed, and after each 409.
  if_failed_or_conflict
};

/// One operation. The generated file has a constexpr Route for each.
struct Route {
  std::string_view operation;
  std::string_view method;
  std::string_view path;
  /// The path at the PDP for a change of a fact, or empty.
  std::string_view container_path;
  Resend resend;
  /// The PDP can wait until this change arrived.
  bool can_wait;
  /// Only the PDP container has it, and not the cloud PDP.
  bool container_only;
};

}  // namespace permit::detail

#endif  // PERMIT_CORE_ROUTE_H
