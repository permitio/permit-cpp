#ifndef PERMIT_VERSION_H
#define PERMIT_VERSION_H

#include <string_view>

/// The version of the SDK as a text, such as `"1.0.0"`. The build and the release read it here.
#define PERMIT_VERSION "1.0.0"

namespace permit {

/// The version of the SDK.
inline constexpr std::string_view version = PERMIT_VERSION;

}  // namespace permit

#endif  // PERMIT_VERSION_H
