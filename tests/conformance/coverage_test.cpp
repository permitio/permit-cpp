#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <stdexcept>
#include <string>

#include "conformance/dispatcher.h"

namespace permit::test {
namespace {

using Operations = std::map<std::string, std::set<std::string>>;

std::string service_of(const std::string& operation) {
  return operation.substr(0, operation.find('.'));
}

/// Returns the methods of each service, and the two that have no operation of their own.
const Operations& operations_of_the_api() {
  static const Operations operations = [] {
    std::ifstream file(std::filesystem::path(PERMIT_API_SPECS) / "ir.json", std::ios::binary);
    if (!file) throw std::runtime_error("cannot read ir.json");
    const nlohmann::json ir = nlohmann::json::parse(file);
    Operations all;
    for (const nlohmann::json& service : ir.at("services")) {
      all[service.at("name").get<std::string>()] = {};
    }
    for (const nlohmann::json& operation : ir.at("operations")) {
      const auto service = operation.at("service").get<std::string>();
      all.at(service).insert(service + "." + operation.at("method").get<std::string>());
    }
    all.at("permit").insert("permit.filterObjects");
    all.at("users").insert("users.getAssignedRoles");
    return all;
  }();
  return operations;
}

class CoverageTest : public testing::TestWithParam<Operations::value_type> {};

TEST_P(CoverageTest, HasEachMethodOfTheService) {
  const auto& [service, expected] = GetParam();
  std::set<std::string> found;
  for (const std::string& operation : Dispatcher().operations()) {
    if (service_of(operation) == service) found.insert(operation);
  }
  EXPECT_THAT(found, testing::ContainerEq(expected));
}

INSTANTIATE_TEST_SUITE_P(Services, CoverageTest, testing::ValuesIn(operations_of_the_api()),
                         [](const auto& test) { return test.param.first; });

TEST(OperationsTest, BelongToAServiceOfTheApi) {
  for (const std::string& operation : Dispatcher().operations()) {
    EXPECT_EQ(operations_of_the_api().count(service_of(operation)), 1U) << operation;
  }
}

}  // namespace
}  // namespace permit::test
