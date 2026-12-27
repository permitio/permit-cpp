#ifndef PERMIT_CORE_FAILURES_H
#define PERMIT_CORE_FAILURES_H

#include <optional>
#include <string>
#include <string_view>

#include <permit/errors.h>

#include "core/deadline.h"
#include "core/endpoint.h"
#include "core/environment.h"
#include "core/redactor.h"
#include "core/route.h"
#include "core/transport.h"

namespace permit::detail {

/// Throws the public errors of one call. Every text goes through the redactor.
struct Failures {
  // It lives on the stack of a call, next to what it refers to.
  // NOLINTBEGIN(cppcoreguidelines-avoid-const-or-ref-data-members)
  const Route& route;
  const Endpoint& endpoint;
  const Redactor& redactor;
  // NOLINTEND(cppcoreguidelines-avoid-const-or-ref-data-members)
  /// The call went to the PDP.
  bool through_pdp = false;
  ProxyFrom proxy_from = ProxyFrom::nowhere;
  /// For the name of the variable that has the proxy.
  Environment environment = read_variable;

  /// For a status outside of 200 to 299.
  [[noreturn]] void throw_status(const HttpReply& reply) const;
  [[noreturn]] void throw_no_reply(const NoReply& error, const Deadline& deadline) const;
  /// Returns the error for a good status and a reply that the SDK cannot use. `problem` is a text
  /// of the SDK, such as `UserRead.key is missing`.
  [[nodiscard]] UnexpectedResponseError unexpected(int status,
                                                   const std::optional<std::string>& request_id,
                                                   std::string_view problem) const;
};

}  // namespace permit::detail

#endif  // PERMIT_CORE_FAILURES_H
