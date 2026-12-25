#ifndef PERMIT_CORE_LOG_H
#define PERMIT_CORE_LOG_H

#include <chrono>
#include <string_view>

#include <permit/client_options.h>

#include "core/route.h"
#include "core/transport.h"

namespace permit::detail {

/// One attempt of a call.
struct Attempt {
  Route route;
  bool through_pdp = false;
  int number = 1;
  std::chrono::milliseconds took{0};
};

/// Writes to the logger of the client, if it has one. Any thread may call it, and no lock may be
/// held. An exception of the logger is ignored, because it must not end a call.
class Log {
 public:
  explicit Log(Logger logger);

  /// Writes such as `create_user POST /v2/facts/{proj_id}/{env_id}/users 201 34 ms attempt 1`.
  void reply(const Attempt& attempt, int status) const noexcept;
  /// Writes the cause in place of the status, such as `timeout`, `lost` or `closed`.
  void no_reply(const Attempt& attempt, NoReply::Cause cause) const noexcept;
  void warning(std::string_view line) const noexcept;

 private:
  void write(const Attempt& attempt, std::string_view result) const;

  Logger logger_;
};

}  // namespace permit::detail

#endif  // PERMIT_CORE_LOG_H
