#include <permit/errors.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <exception>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace permit::test {
namespace {

ApiErrorDetails conflict() {
  ApiErrorDetails details;
  details.status = 409;
  details.code = "DUPLICATE_ENTITY";
  details.request_id = "1a2b";
  details.additional_info = JsonObject{{"key", "anna"}};
  details.retry_after = std::chrono::seconds(2);
  return details;
}

TEST(ErrorsTest, AnApiErrorHasWhatTheReplySays) {
  const ConflictError error("create_user", "create_user: status 409", conflict());
  EXPECT_STREQ(error.what(), "create_user: status 409");
  EXPECT_EQ(error.operation(), "create_user");
  EXPECT_EQ(error.status(), 409);
  EXPECT_TRUE(error.code() == "DUPLICATE_ENTITY");
  EXPECT_EQ(error.request_id(), "1a2b");
  EXPECT_EQ(error.details().additional_info.dump(), R"({"key":"anna"})");
  EXPECT_EQ(error.details().retry_after, std::chrono::milliseconds(2000));
}

TEST(ErrorsTest, AnErrorWithoutACodeEqualsNoCode) {
  const ApiError error("get_user", "get_user: status 418", ApiErrorDetails{});
  EXPECT_FALSE(error.code() == "NOT_FOUND");
  EXPECT_EQ(error.code(), std::nullopt);
}

TEST(ErrorsTest, AnUnexpectedReplyHasItsStatus) {
  const UnexpectedResponseError error("check", "check: unexpected reply", 200, "1a2b");
  EXPECT_EQ(error.status(), 200);
  EXPECT_EQ(error.request_id(), "1a2b");
}

TEST(ErrorsTest, EachClassIsCaughtAsItsBase) {
  static_assert(std::is_base_of_v<ApiError, UnauthorizedError>);
  static_assert(std::is_base_of_v<ApiError, ForbiddenError>);
  static_assert(std::is_base_of_v<ApiError, NotFoundError>);
  static_assert(std::is_base_of_v<ApiError, ConflictError>);
  static_assert(std::is_base_of_v<ApiError, ValidationError>);
  static_assert(std::is_base_of_v<ApiError, RateLimitError>);
  static_assert(std::is_base_of_v<ApiError, ServerError>);
  static_assert(std::is_base_of_v<ConnectionError, TimeoutError>);
  static_assert(std::is_base_of_v<Error, ApiError>);
  static_assert(std::is_base_of_v<Error, ConnectionError>);
  static_assert(std::is_base_of_v<Error, UnexpectedResponseError>);
  static_assert(!std::is_base_of_v<ApiError, UnexpectedResponseError>);
  static_assert(std::is_base_of_v<std::runtime_error, Error>);
}

TEST(ErrorsTest, ACopyCannotThrow) {
  static_assert(std::is_nothrow_copy_constructible_v<ConflictError>);
  static_assert(std::is_nothrow_copy_constructible_v<TimeoutError>);
  static_assert(std::is_nothrow_copy_constructible_v<UnexpectedResponseError>);
  std::exception_ptr kept;
  try {
    throw ConflictError("create_user", "create_user: status 409", conflict());
  } catch (const Error& error) {
    kept = std::current_exception();
    EXPECT_EQ(error.operation(), "create_user");
  }
  EXPECT_THROW(std::rethrow_exception(kept), ApiError);
}

}  // namespace
}  // namespace permit::test
