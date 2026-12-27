#include "core/log.h"

#include <string>
#include <utility>

namespace permit::detail {
namespace {

std::string_view name_of(NoReply::Cause cause) {
  switch (cause) {
    case NoReply::Cause::not_sent:
      return "not_sent";
    case NoReply::Cause::proxy_password:
      return "proxy_password";
    case NoReply::Cause::lost:
      return "lost";
    case NoReply::Cause::timeout:
      return "timeout";
    case NoReply::Cause::closed:
      return "closed";
    case NoReply::Cause::too_large:
      return "too_large";
  }
  return "lost";
}

/// The path of the route, which has no key.
std::string_view path_of(const Attempt& attempt) {
  const bool is_fact = attempt.through_pdp && !attempt.route.container_path.empty();
  return is_fact ? attempt.route.container_path : attempt.route.path;
}

template <class Write>
void ignore_errors_of(Write write) noexcept {
  try {
    write();
  } catch (...) {
    return;
  }
}

}  // namespace

Log::Log(Logger logger) : logger_(std::move(logger)) {}

void Log::reply(const Attempt& attempt, int status) const noexcept {
  if (logger_) ignore_errors_of([&] { write(attempt, std::to_string(status)); });
}

void Log::no_reply(const Attempt& attempt, NoReply::Cause cause) const noexcept {
  if (logger_) ignore_errors_of([&] { write(attempt, name_of(cause)); });
}

void Log::warning(std::string_view line) const noexcept {
  if (logger_) ignore_errors_of([&] { logger_(LogLevel::warning, line); });
}

void Log::write(const Attempt& attempt, std::string_view result) const {
  std::string line(attempt.route.operation);
  line.append(" ").append(attempt.route.method).append(" ").append(path_of(attempt));
  line.append(" ").append(result).append(" ").append(std::to_string(attempt.took.count()));
  line.append(" ms attempt ").append(std::to_string(attempt.number));
  logger_(LogLevel::debug, line);
}

}  // namespace permit::detail
