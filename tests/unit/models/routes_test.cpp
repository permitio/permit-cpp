#include "generated/routes.h"

#include <gtest/gtest.h>

namespace permit::test {
namespace {

using detail::Resend;
using detail::Route;
namespace routes = detail::routes;

TEST(RoutesTest, ARouteHasWhatTheApiSays) {
  constexpr Route route = routes::create_user;
  EXPECT_EQ(route.operation, "create_user");
  EXPECT_EQ(route.method, "POST");
  EXPECT_EQ(route.path, "/v2/facts/{proj_id}/{env_id}/users");
  EXPECT_EQ(route.container_path, "/facts/users");
  EXPECT_EQ(route.resend, Resend::if_refused);
  EXPECT_TRUE(route.can_wait);
  EXPECT_FALSE(route.container_only);
}

TEST(RoutesTest, ACallThatNeverGoesThroughThePdpHasNoPathThere) {
  EXPECT_EQ(routes::create_resource.container_path, "");
  EXPECT_FALSE(routes::create_resource.can_wait);
}

TEST(RoutesTest, SomeCallsNeedThePdpContainer) {
  EXPECT_TRUE(routes::get_local_role_assignments.container_only);
}

}  // namespace
}  // namespace permit::test
