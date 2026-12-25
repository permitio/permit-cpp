#ifndef PERMIT_TIMESTAMP_H
#define PERMIT_TIMESTAMP_H

#include <chrono>

namespace permit {

/// A time in UTC, with the microseconds that the API gives.
using Timestamp = std::chrono::time_point<std::chrono::system_clock, std::chrono::microseconds>;

}  // namespace permit

#endif  // PERMIT_TIMESTAMP_H
