#include "client/caller.h"

#include <stdexcept>

namespace permit::detail {
namespace {

void require_at_least_one(const Call& call, std::string_view name, int value) {
  if (value >= 1) return;
  std::string message(call.route.operation);
  message.append(": ").append(name).append(" is below 1");
  throw std::invalid_argument(message);
}

}  // namespace

void Caller::check_paging(const Call& call, const ListOptions& options) {
  require_at_least_one(call, "page", options.page);
  require_at_least_one(call, "per_page", options.per_page.value_or(1));
}

void Caller::add_paging(Call& call, const ListOptions& options) {
  check_paging(call, options);
  call.query.add_number("page", options.page).add_number("per_page", options.per_page);
}

}  // namespace permit::detail
