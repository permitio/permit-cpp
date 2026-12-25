#include <permit/services/environments.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <string>
#include <vector>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::Field;

using EnvironmentsServiceTest = ServiceTest;

/// A list with one environment.
constexpr const char* environments_json = R"([{
  "key": "dev", "id": "1", "name": "Dev", "organization_id": "o", "project_id": "p",
  "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
}])";

TEST_F(EnvironmentsServiceTest, ListReadsAnyProject) {
  server.then(200, environments_json);
  EXPECT_THAT(client.environments().list("another", {2, 5}).items,
              ElementsAre(Field(&EnvironmentRead::key, "dev")));
  EXPECT_EQ(server.only_request().line, "GET /v2/projects/another/envs?page=2&per_page=5");
}

TEST_F(EnvironmentsServiceTest, AllReadsToTheFirstEmptyPage) {
  server.then(200, environments_json).then(200, "[]");
  std::vector<std::string> keys;
  for (const EnvironmentRead& environment : client.environments().all("p")) {
    keys.push_back(environment.key);
  }
  EXPECT_THAT(keys, ElementsAre("dev"));
  EXPECT_EQ(server.requests().at(1).line, "GET /v2/projects/p/envs?page=2&per_page=100");
}

}  // namespace
}  // namespace permit::test
