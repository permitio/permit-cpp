#ifndef PERMIT_SERVICES_ASSIGNING_H
#define PERMIT_SERVICES_ASSIGNING_H

#include <initializer_list>
#include <string_view>

#include "core/call.h"
#include "generated/codecs.h"

namespace permit::detail {

/// Makes the call of a route that assigns one role to one user.
///
/// The API returns an assignment that exists already, so these routes are sent again after a
/// failure. This one role is the exception: it only adds a user to a tenant, and the API answers
/// 409 if it has to do that twice. A second request would then report the first one as a conflict.
template <class Assignment>
Call assigning(const Route& route, const Assignment& assignment,
               std::initializer_list<std::string_view> keys = {}) {
  Call call = Call::fact(route, keys);
  call.body = Codec<Assignment>::write(assignment);
  if (assignment.role == "__role_tenant_association") call.route.resend = Resend::if_refused;
  return call;
}

}  // namespace permit::detail

#endif  // PERMIT_SERVICES_ASSIGNING_H
