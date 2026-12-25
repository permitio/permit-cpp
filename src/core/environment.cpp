#include "core/environment.h"

#include <cstdlib>

namespace permit::detail {

std::optional<std::string> read_variable(const char* name) {
  // NOLINTNEXTLINE(concurrency-mt-unsafe): it is safe as long as nobody changes the environment.
  const char* const value = std::getenv(name);
  if (value == nullptr) return std::nullopt;
  return value;
}

}  // namespace permit::detail
