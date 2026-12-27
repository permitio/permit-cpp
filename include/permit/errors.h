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
///
/// Catch the classes that your application can act on, and this one for all other failures:
///
///     try {
///       std::cout << client.users().get("alice").key;
///     } catch (const permit::NotFoundError&) {
///       std::cout << "There is no such user";
///     } catch (const permit::ApiError& error) {
///       std::cout << "Status " << error.status() << ": " << error.what();
///     } catch (const permit::Error& error) {
///       std::cout << "No answer: " << error.what();
///     }
class Error : public std::runtime_error {
 public:
  /// For the SDK, and for the tests of an application. operation() returns `operation`, and what()
  /// returns `message`.
  Error(const std::string& operation, const std::string& message)
      : std::runtime_error(message), operation_(std::make_shared<const std::string>(operation)) {}

  /// The operation that failed, such as `create_user`.
  [[nodiscard]] const std::string& operation() const noexcept { return *operation_; }

 private:
  std::shared_ptr<const std::string> operation_;  // so that a copy cannot throw
};

/// One field that the API refused.
struct FieldError {
  /// Where the field is, such as `body.email`.
  std::string location;
  /// What is wrong with it.
  std::string message;
  /// The kind of the problem, if the reply names it.
  std::optional<std::string> type{};
};

/// What an error reply says.
struct ApiErrorDetails {
  /// The HTTP status.
  int status = 0;
  /// The error code of the API, such as `DUPLICATE_ENTITY`.
  std::optional<std::string> code{};
  /// What went wrong, in words. After status 400 of UserInvitesService::approve it can have
  /// personal data, and what() does not repeat it.
  std::optional<std::string> detail{};
  /// More about the error, in the form that the API gives. It is null if there is none.
  Json additional_info{};
  /// The ID to give to the support of Permit.
  std::optional<std::string> request_id{};
  /// The fields that the API refused.
  std::vector<FieldError> errors{};
  /// The time to wait before another call, if the reply names it.
  std::optional<std::chrono::milliseconds> retry_after{};
};

/// The API or the PDP answered with an error status.
class ApiError : public Error {
 public:
  /// For the SDK, and for the tests of an application. operation() returns `operation`, what()
  /// returns `message`, and details() returns `details`.
  ApiError(const std::string& operation, const std::string& message, ApiErrorDetails details)
      : Error(operation, message),
        details_(std::make_shared<const ApiErrorDetails>(std::move(details))) {}

  /// The HTTP status.
  [[nodiscard]] int status() const noexcept { return details_->status; }
  /// The error code of the API, such as `DUPLICATE_ENTITY`.
  [[nodiscard]] const std::optional<std::string>& code() const noexcept { return details_->code; }
  /// The ID to give to the support of Permit.
  [[nodiscard]] const std::optional<std::string>& request_id() const noexcept {
    return details_->request_id;
  }
  /// Everything that the reply says.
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
  /// For the SDK, and for the tests of an application. what() returns `message`, and the other
  /// arguments are what the methods with their names return.
  UnexpectedResponseError(const std::string& operation, const std::string& message, int status,
                          std::optional<std::string> request_id)
      : Error(operation, message),
        status_(status),
        request_id_(std::make_shared<const std::optional<std::string>>(std::move(request_id))) {}

  /// The HTTP status.
  [[nodiscard]] int status() const noexcept { return status_; }
  /// The ID to give to the support of Permit.
  [[nodiscard]] const std::optional<std::string>& request_id() const noexcept {
    return *request_id_;
  }

 private:
  int status_;
  std::shared_ptr<const std::optional<std::string>> request_id_;
};

}  // namespace permit

#endif  // PERMIT_ERRORS_H
