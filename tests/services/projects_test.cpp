#include <permit/services/projects.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <string>
#include <vector>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::Field;

using ProjectsServiceTest = ServiceTest;

constexpr const char* project_json = R"({
  "key": "shop", "id": "1", "name": "Shop", "organization_id": "o",
  "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

TEST_F(ProjectsServiceTest, AllReadsToTheFirstEmptyPage) {
  server.then(200, std::string("[") + project_json + "]").then(200, "[]");
  std::vector<std::string> keys;
  for (const ProjectRead& project : client.projects().all()) keys.push_back(project.key);
  EXPECT_THAT(keys, ElementsAre("shop"));
  EXPECT_EQ(server.requests().at(1).line, "GET /v2/projects?page=2&per_page=100");
}

TEST_F(ProjectsServiceTest, NoCallLooksTheScopeUp) {
  ClientOptions own = options(server);
  own.scope.reset();
  const ProjectsService projects = Client(own).projects();
  server.then(200, "[]")
      .then(200, project_json)
      .then(200, project_json)
      .then(200, project_json)
      .then(204, "");
  static_cast<void>(projects.list());
  static_cast<void>(projects.get("shop"));
  projects.create(ProjectCreate("shop", "Shop"));
  projects.update("shop", ProjectUpdate());
  projects.remove("shop");
  EXPECT_THAT(server.requests(), ElementsAre(Field(&Received::line, "GET /v2/projects?page=1"),
                                             Field(&Received::line, "GET /v2/projects/shop"),
                                             Field(&Received::line, "POST /v2/projects"),
                                             Field(&Received::line, "PATCH /v2/projects/shop"),
                                             Field(&Received::line, "DELETE /v2/projects/shop")));
}

}  // namespace
}  // namespace permit::test
