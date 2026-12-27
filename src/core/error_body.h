#ifndef PERMIT_CORE_ERROR_BODY_H
#define PERMIT_CORE_ERROR_BODY_H

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <permit/errors.h>
#include <permit/json.h>

namespace permit::detail {

/// What an error reply says, as the server wrote it. Clean each text before showing it.
struct ErrorBody {
  std::optional<std::string> id{};
  std::optional<std::string> title{};
  std::optional<std::string> code{};
  /// What went wrong.
  std::optional<std::string> message{};
  /// The fields of the request that the server refused, or its reports on a condition set.
  std::vector<FieldError> fields{};
  Json additional_info{};
  /// The API answers this for a path that it does not have, and also for some objects.
  bool is_unknown_path = false;
};

/// Reads the body of an error reply. It never fails: a body that is no JSON object, such as an HTML
/// page of a proxy, gives an empty result, and a part of another type is left out. So is an
/// `additional_info` that is not valid JSON, because it can hold any value.
///
/// It never reads `input` and `token`, because they repeat what the caller sent.
ErrorBody read_error_body(std::string_view body);

}  // namespace permit::detail

#endif  // PERMIT_CORE_ERROR_BODY_H
