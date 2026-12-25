// Plays every wire case. run.py starts this program with the stub server of the kit.
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <vector>

#include "conformance/cases.h"
#include "conformance/values.h"

namespace permit::test {
namespace {

using nlohmann::json;
using testing::Contains;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;
using testing::ThrowsMessage;

const std::vector<Case>& all_cases() {
  static const std::vector<Case> cases =
      read_cases(std::filesystem::path(PERMIT_API_SPECS) / "conformance");
  return cases;
}

Stub& stub() {
  static Stub running = [] {
    // NOLINTNEXTLINE(concurrency-mt-unsafe): this program never changes its environment.
    const char* const line = std::getenv("PERMIT_STUB");
    if (line == nullptr) {
      throw std::runtime_error(
          "there is no stub server: python3 tests/conformance/run.py starts "
          "it, and then this program");
    }
    return Stub(line);
  }();
  return running;
}

class ConformanceTest : public testing::TestWithParam<Case> {};

TEST_P(ConformanceTest, Passes) {
  const json wire_case = stub().load(GetParam().id);
  const json result = play(wire_case, *GetParam().secrets, stub());
  for (const std::string& problem : stub().judge(result)) ADD_FAILURE() << problem;
  if (!HasFailure() && result.contains("unsupported")) {
    GTEST_SKIP() << result.at("unsupported").get<std::string>();
  }
}

INSTANTIATE_TEST_SUITE_P(Cases, ConformanceTest, testing::ValuesIn(all_cases()),
                         [](const auto& test) { return name_of_test(test.param.id); });

/// The cases above mean something only if a mistake makes them fail.
class RunnerTest : public testing::Test {
 public:
  /// Loads a case, and finds the secrets of its file.
  json load(const std::string& id) {
    const auto found = std::find_if(all_cases().begin(), all_cases().end(),
                                    [&](const Case& each) { return each.id == id; });
    if (found == all_cases().end()) throw std::runtime_error("there is no case " + id);
    secrets = *found->secrets;
    return stub().load(id);
  }

  json secrets{};
};

TEST_F(RunnerTest, FindsNoProblemInARightResult) {
  EXPECT_THAT(stub().judge(play(load("permit.getScope/all"), secrets, stub())), IsEmpty());
}

TEST_F(RunnerTest, FindsAWrongResult) {
  json result = play(load("permit.getScope/all"), secrets, stub());
  result["ok"]["project"] = "another";
  EXPECT_THAT(stub().judge(result), Contains(HasSubstr("project")));
}

TEST_F(RunnerTest, FindsARequestThatNeverCame) {
  const json wire_case = load("permit.getScope/all");
  EXPECT_THAT(stub().judge({{"ok", wire_case.at("ok")}}), Contains(HasSubstr("request")));
}

TEST_F(RunnerTest, FindsAnArgumentThatNobodyReads) {
  json wire_case = load("permit.getScope/all");
  wire_case["args"]["query"]["page"] = 1;
  EXPECT_THAT([&] { play(wire_case, secrets, stub()); },
              ThrowsMessage<UsageError>(HasSubstr("/query/page")));
}

TEST_F(RunnerTest, FindsAKeyOfACaseThatNobodyKnows) {
  json wire_case = load("permit.getScope/all");
  wire_case["colour"] = "red";
  EXPECT_THAT([&] { play(wire_case, secrets, stub()); },
              ThrowsMessage<UsageError>(HasSubstr("colour")));
}

TEST_F(RunnerTest, SaysThatCppCannotMakeACall) {
  json wire_case = load("users.get/all");
  wire_case["args"]["path"]["user_id"] = nullptr;
  EXPECT_EQ(play(wire_case, secrets, stub()), json({{"unsupported", "typed"}}));
}

TEST_F(RunnerTest, FindsACaseThatMayNotBeSkipped) {
  static_cast<void>(load("permit.getScope/all"));
  EXPECT_THAT(stub().judge({{"unsupported", "typed"}}), Not(IsEmpty()));
}

TEST_F(RunnerTest, CollectsWhatTheSdkShows) {
  json wire_case = load("permit.getScope/error");
  wire_case["client"] = {{"log", true}};
  const json texts = play(wire_case, secrets, stub()).at("texts");
  const auto shown = texts.get<std::vector<std::string>>();
  EXPECT_THAT(shown, Contains(HasSubstr(stub().api())));             // the client
  EXPECT_THAT(shown, Contains(HasSubstr("What is wrong")));          // the error
  EXPECT_THAT(shown, Contains(HasSubstr("GET /v2/api-key/scope")));  // the log
}

TEST(CasesTest, HaveNamesThatGoogleTestTakes) {
  EXPECT_EQ(name_of_test("users.get/refuses-key-é"), "users_get_refuses_key___");
}

/// A folder with one file, which is gone after the test.
class Folder {
 public:
  explicit Folder(const std::string& contents)
      : path_(std::filesystem::path(testing::TempDir()) / "permit_cases_test") {
    std::filesystem::create_directory(path_);
    std::ofstream(path_ / "users.json") << contents;
  }
  Folder(const Folder&) = delete;
  Folder& operator=(const Folder&) = delete;
  ~Folder() {
    std::error_code ignored;
    std::filesystem::remove_all(path_, ignored);
  }
  [[nodiscard]] const std::filesystem::path& path() const noexcept { return path_; }

 private:
  std::filesystem::path path_;
};

TEST(CasesTest, AreNotAFolderWithoutACase) {
  const Folder folder(R"({"format": 1, "secrets": {}, "cases": []})");
  EXPECT_THAT([&] { read_cases(folder.path()); },
              ThrowsMessage<std::runtime_error>(HasSubstr("no case")));
}

TEST(CasesTest, HaveAFormatThatTheRunnerKnows) {
  const Folder folder(R"({"format": 2, "secrets": {}, "cases": [{"id": "users.get/all"}]})");
  EXPECT_THAT([&] { read_cases(folder.path()); },
              ThrowsMessage<std::runtime_error>(HasSubstr("format 2")));
}

TEST(CasesTest, HaveNoKeyThatNobodyKnows) {
  const Folder folder(R"({"format": 1, "secrets": {}, "colour": 1, "cases": [{"id": "a.b/c"}]})");
  EXPECT_THAT([&] { read_cases(folder.path()); }, ThrowsMessage<UsageError>(HasSubstr("colour")));
}

}  // namespace
}  // namespace permit::test

int main(int argc, char** argv) {
  try {
    testing::InitGoogleMock(&argc, argv);
    const int result = RUN_ALL_TESTS();
    if (testing::UnitTest::GetInstance()->test_to_run_count() == 0) {
      throw std::runtime_error("the filter matches no test");
    }
    return result;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
