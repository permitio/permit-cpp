#ifndef PERMIT_CORE_ENVIRONMENT_H
#define PERMIT_CORE_ENVIRONMENT_H

#include <functional>
#include <optional>
#include <string>

namespace permit::detail {

/// Reads one variable of the environment, or nothing if there is none with this name.
using Environment = std::function<std::optional<std::string>(const char* name)>;

/// Reads a variable of this process.
std::optional<std::string> read_variable(const char* name);

}  // namespace permit::detail

#endif  // PERMIT_CORE_ENVIRONMENT_H
