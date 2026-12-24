#ifndef PERMIT_ERRORS_H
#define PERMIT_ERRORS_H

#include <chrono>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <permit/json.h>

namespace permit {

/// A call that failed. what() names the operation and says what to do. It never holds a secret.
class Error : public std::runtime_error {
 public:
  Error(const std::string& operation, const std::string& message)
      : std::runtime_error(message), operation_(std::make_shared<const std::string>(operation)) {}

  /// The operation that failed, such as `create_user`.
  [[nodiscard]] const std::string& operation() const noexcept { return *operation_; }

 private:
  std::shared_ptr<const std::string> operation_;  // so that a copy cannot throw
};

/// One field that the API refused.
struct FieldError {
  std::string location;
  std::string message;
  std::optional<std::string> type{};
};

/// What an error reply says.
struct ApiErrorDetails {
  int status = 0;
  /// The error code of the API, such as `DUPLICATE_ENTITY`.
  std::optional<std::string> code{};
  std::optional<std::string> detail{};
  Json additional_info{};
  /// The ID to give to the support of Permit.
  std::optional<std::string> request_id{};
  std::vector<FieldError> errors{};
  std::optional<std::chrono::milliseconds> retry_after{};
};

/// The API or the PDP answered with an error status.
class ApiError : public Error {
 public:
  ApiError(const std::string& operation, const std::string& message, ApiErrorDetails details)
      : Error(operation, message),
        details_(std::make_shared<const ApiErrorDetails>(std::move(details))) {}

  [[nodiscard]] int status() const noexcept { return details_->status; }
  [[nodiscard]] const std::optional<std::string>& code() const noexcept { return details_->code; }
  [[nodiscard]] const std::optional<std::string>& request_id() const noexcept {
    return details_->request_id;
  }
  [[nodiscard]] const ApiErrorDetails& details() const noexcept { return *details_; }

 private:
  std::shared_ptr<const ApiErrorDetails> details_;
};

/// Status 401.
class UnauthorizedError final : public ApiError {
 public:
  using ApiError::ApiError;
};
/// Status 403.
class ForbiddenError final : public ApiError {
 public:
  using ApiError::ApiError;
};
/// Status 404.
class NotFoundError final : public ApiError {
 public:
  using ApiError::ApiError;
};
/// Status 409.
class ConflictError final : public ApiError {
 public:
  using ApiError::ApiError;
};
/// Status 422. details().errors has the fields.
class ValidationError final : public ApiError {
 public:
  using ApiError::ApiError;
};
/// Status 429 after the retries. details().retry_after has the time to wait, if the reply named it.
class RateLimitError final : public ApiError {
 public:
  using ApiError::ApiError;
};
/// Status 500 and above, after the retries.
class ServerError final : public ApiError {
 public:
  using ApiError::ApiError;
};

/// No reply came: the server cannot be reached, the connection broke, or the client was closed.
class ConnectionError : public Error {
 public:
  using Error::Error;
};
/// No complete reply came within the time limit of the call.
class TimeoutError final : public ConnectionError {
 public:
  using ConnectionError::ConnectionError;
};

/// The reply is not what the operation returns, although its status is good. Or it is a redirect,
/// which the client does not follow.
class UnexpectedResponseError final : public Error {
 public:
  UnexpectedResponseError(const std::string& operation, const std::string& message, int status,
                          std::optional<std::string> request_id)
      : Error(operation, message),
        status_(status),
        request_id_(std::make_shared<const std::optional<std::string>>(std::move(request_id))) {}

  [[nodiscard]] int status() const noexcept { return status_; }
  [[nodiscard]] const std::optional<std::string>& request_id() const noexcept {
    return *request_id_;
  }

 private:
  int status_;
  std::shared_ptr<const std::optional<std::string>> request_id_;
};

}  // namespace permit

#endif  // PERMIT_ERRORS_H
