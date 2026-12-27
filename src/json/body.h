#ifndef PERMIT_JSON_BODY_H
#define PERMIT_JSON_BODY_H

#include <string>
#include <string_view>

#include <permit/json.h>

namespace permit::detail {

/// Reads the body of a reply. Throws InvalidReply for a body that is not one JSON value of at most
/// 220 levels, or that has a name twice in one object. The text of the error is one of the SDK, and
/// has nothing of the body.
Json read_body(std::string_view body);

/// Which numbers a request can have.
enum class Numbers {
  /// Every number, for a request that stores nothing.
  any,
  /// Numbers from -2^63 to 2^64-1, because the API cannot store others.
  stored
};

/// Writes the body of a request in one line. Throws std::invalid_argument for a text that is not
/// valid UTF-8, a number that cannot be stored, and more than 200 levels. The text of the error has
/// the operation and the path of the field, such as "create_user: attributes.name is not valid
/// UTF-8", and never the value.
std::string write_body(std::string_view operation, const Json& body, Numbers numbers);

}  // namespace permit::detail

#endif  // PERMIT_JSON_BODY_H
