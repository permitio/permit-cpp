#ifndef PERMIT_SERVICES_APPROVAL_H
#define PERMIT_SERVICES_APPROVAL_H

#include <string_view>

#include <permit/json.h>
#include <permit/models.h>

namespace permit::detail {

/// Writes the body of a call that approves an access request. Throws std::invalid_argument for a
/// review with a role: the API ignores it and gives the role of the request, so the caller would
/// think that the user got another role.
Json approval(std::string_view operation, const AccessRequestReview& review);

}  // namespace permit::detail

#endif  // PERMIT_SERVICES_APPROVAL_H
