#include "client/settings.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace permit::test {
namespace {

using detail::read_settings;
using detail::Settings;
using testing::AllOf;
using testing::ElementsAre;
using testing::Field;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;
using testing::Optional;
using testing::StartsWith;
using namespace std::chrono_literals;

using Variables = std::map<std::string, std::string>;

/// The options with an API key.
ClientOptions with_key() {
  ClientOptions options;
  options.api_key = "permit_key_a";
  return options;
}

Settings read(const ClientOptions& options, const Variables& variables = {}) {
  return read_settings(options, [&](const char* name) -> std::optional<std::string> {
    const auto found = variables.find(name);
    if (found == variables.end()) return std::nullopt;
    return found->second;
  });
}

/// Returns the text of the error that these options give.
std::string refusal(const ClientOptions& options, const Variables& variables = {}) {
  try {
    static_cast<void>(read(options, variables));
  } catch (const std::invalid_argument& error) {
    return error.what();
  }
  return "no error";
}

/// Returns the text of the error after `change` of good options.
std::string refusal_after(const std::function<void(ClientOptions&)>& change) {
  ClientOptions options = with_key();
  change(options);
  return refusal(options);
}

TEST(SettingsTest, HasTheDefaults) {
  const Settings settings = read(with_key());
  EXPECT_EQ(settings.api_key, "permit_key_a");
  EXPECT_EQ(settings.api.base(), "https://api.permit.io");
  EXPECT_EQ(settings.pdp.base(), "http://localhost:7766");
  EXPECT_EQ(settings.pdp.kind(), detail::Endpoint::Kind::pdp);
  EXPECT_EQ(settings.api_timeout, 30s);
  EXPECT_EQ(settings.pdp_timeout, 30s);
  EXPECT_EQ(settings.retry.max_retries, 3);
  EXPECT_FALSE(settings.scope);
  EXPECT_THAT(settings.default_tenant, Optional(std::string("default")));
  EXPECT_FALSE(settings.facts_via_pdp);
  EXPECT_FALSE(settings.ca_file);
  EXPECT_EQ(settings.proxy, "");
  EXPECT_THAT(settings.secrets, ElementsAre("permit_key_a"));
  EXPECT_THAT(settings.warnings, IsEmpty());
}

TEST(SettingsTest, ReadsTheEnvironment) {
  const Settings settings = read({}, {{"PERMIT_API_KEY", "permit_key_b"},
                                      {"PERMIT_API_URL", "https://api.test/"},
                                      {"PERMIT_PDP_URL", "http://pdp.test:7000/base"}});
  EXPECT_EQ(settings.api_key, "permit_key_b");
  EXPECT_EQ(settings.api.base(), "https://api.test");
  EXPECT_EQ(settings.pdp.base(), "http://pdp.test:7000/base");
}

TEST(SettingsTest, CodeWinsOverTheEnvironment) {
  ClientOptions options = with_key();
  options.api_url = "https://code.test";
  options.pdp_url = "http://code.test:1";
  const Settings settings = read(options, {{"PERMIT_API_KEY", "other"},
                                           {"PERMIT_API_URL", "not a URL"},
                                           {"PERMIT_PDP_URL", "not a URL"}});
  EXPECT_EQ(settings.api_key, "permit_key_a");
  EXPECT_EQ(settings.api.base(), "https://code.test");
  EXPECT_EQ(settings.pdp.base(), "http://code.test:1");
}

TEST(SettingsTest, AnEmptyVariableCountsAsNotSet) {
  const Settings settings = read(with_key(), {{"PERMIT_API_URL", ""}, {"PERMIT_PDP_URL", ""}});
  EXPECT_EQ(settings.api.base(), "https://api.permit.io");
  EXPECT_EQ(settings.pdp.base(), "http://localhost:7766");
  EXPECT_EQ(refusal({}, {{"PERMIT_API_KEY", ""}}), refusal({}));
}

TEST(SettingsTest, AMissingKeySaysWhereToSetIt) {
  EXPECT_EQ(refusal({}), "There is no API key. Set ClientOptions::api_key, or PERMIT_API_KEY");
}

TEST(SettingsTest, RefusesAnEmptyTextInCode) {
  for (const char* text : {"", " ", "\n"}) {
    EXPECT_THAT(refusal_after([&](ClientOptions& options) { options.api_key = text; }),
                StartsWith("ClientOptions::api_key is empty"));
    EXPECT_THAT(refusal_after([&](ClientOptions& options) { options.api_url = text; }),
                StartsWith("ClientOptions::api_url "));
    EXPECT_THAT(refusal_after([&](ClientOptions& options) { options.pdp_url = text; }),
                StartsWith("ClientOptions::pdp_url "));
    EXPECT_THAT(refusal_after([&](ClientOptions& options) { options.default_tenant = text; }),
                StartsWith("ClientOptions::default_tenant is blank"));
    EXPECT_THAT(refusal_after([&](ClientOptions& options) { options.ca_file = text; }),
                StartsWith("ClientOptions::ca_file "));
    EXPECT_THAT(refusal_after([&](ClientOptions& options) { options.proxy = text; }),
                StartsWith("ClientOptions::proxy "));
  }
}

TEST(SettingsTest, NoErrorShowsTheValue) {
  for (const char* key : {"hidden key", "hidden\nkey", "hidden\xC3\xA9", "hidden\x7F"}) {
    EXPECT_THAT(refusal_after([&](ClientOptions& options) { options.api_key = key; }),
                AllOf(StartsWith("ClientOptions::api_key "), Not(HasSubstr("hidden"))));
    EXPECT_THAT(refusal({}, {{"PERMIT_API_KEY", key}}),
                AllOf(StartsWith("PERMIT_API_KEY "), Not(HasSubstr("hidden"))));
  }
  EXPECT_THAT(refusal(with_key(), {{"PERMIT_API_URL", "https://hidden:x@api.test"}}),
              AllOf(StartsWith("PERMIT_API_URL "), Not(HasSubstr("hidden"))));
  EXPECT_THAT(refusal(with_key(), {{"PERMIT_PDP_URL", "ftp://hidden"}}),
              AllOf(StartsWith("PERMIT_PDP_URL "), Not(HasSubstr("hidden"))));
}

TEST(SettingsTest, EachServerHasItsOwnTimeLimit) {
  ClientOptions options = with_key();
  options.timeout = 5s;
  EXPECT_EQ(read(options).api_timeout, 5s);
  EXPECT_EQ(read(options).pdp_timeout, 5s);
  options.api_timeout = 6s;
  options.pdp_timeout = 100ms;
  EXPECT_EQ(read(options).api_timeout, 6s);
  EXPECT_EQ(read(options).pdp_timeout, 100ms);
}

TEST(SettingsTest, RefusesTimesThatMakeNoSense) {
  for (const auto time : {0ms, -1ms}) {
    EXPECT_EQ(refusal_after([&](ClientOptions& options) { options.timeout = time; }),
              "ClientOptions::timeout is not positive");
    EXPECT_EQ(refusal_after([&](ClientOptions& options) { options.api_timeout = time; }),
              "ClientOptions::api_timeout is not positive");
    EXPECT_EQ(refusal_after([&](ClientOptions& options) { options.pdp_timeout = time; }),
              "ClientOptions::pdp_timeout is not positive");
  }
  for (const auto backoff : {-1ms, std::chrono::milliseconds(1h) + 1ms}) {
    EXPECT_EQ(refusal_after([&](ClientOptions& options) { options.retry.max_backoff = backoff; }),
              "ClientOptions::retry.max_backoff is not between 0 and 1 hour");
  }
  EXPECT_EQ(refusal_after([](ClientOptions& options) { options.retry.max_retries = -1; }),
            "ClientOptions::retry.max_retries is negative");
  EXPECT_EQ(refusal_after([](ClientOptions& options) {
              options.facts_via_pdp = true;
              options.wait_for_sync = SyncWait(-1ms);
            }),
            "ClientOptions::wait_for_sync has a negative time");
}

TEST(SettingsTest, TakesTheLimitsThemselves) {
  ClientOptions options = with_key();
  options.timeout = 1ms;
  options.retry = {0, 1h};
  options.facts_via_pdp = true;
  options.wait_for_sync = SyncWait(0ms, SyncPolicy::fail);
  const Settings settings = read(options);
  EXPECT_EQ(settings.retry.max_backoff, 1h);
  EXPECT_THAT(settings.wait_for_sync,
              Optional(Field(&SyncWait::policy, Optional(SyncPolicy::fail))));
}

TEST(SettingsTest, AWaitNeedsFactsThroughThePdp) {
  EXPECT_THAT(refusal_after([](ClientOptions& options) { options.wait_for_sync = SyncWait(1s); }),
              AllOf(StartsWith("ClientOptions::wait_for_sync "), HasSubstr("facts_via_pdp")));
}

TEST(SettingsTest, ChecksTheKeysOfTheScope) {
  ClientOptions good = with_key();
  good.scope = Scope("p");
  EXPECT_THAT(read(good).scope, Optional(Field(&Scope::project, Optional(std::string("p")))));

  const auto refusal_of = [](const Scope& scope) {
    return refusal_after([&](ClientOptions& options) { options.scope = scope; });
  };
  EXPECT_EQ(refusal_of(Scope()), "ClientOptions::scope.project is not set");
  Scope only_environment;
  only_environment.environment = "e";
  EXPECT_EQ(refusal_of(only_environment), "ClientOptions::scope.project is not set");
  EXPECT_THAT(refusal_of(Scope("a/b", "e")),
              AllOf(StartsWith("ClientOptions::scope.project has a slash"), Not(HasSubstr("a/b"))));
  EXPECT_THAT(refusal_of(Scope("p", "..")), StartsWith("ClientOptions::scope.environment "));
  EXPECT_THAT(refusal_of(Scope("p", "a?b")), StartsWith("ClientOptions::scope.environment "));
}

TEST(SettingsTest, NoDefaultTenantIsPossible) {
  ClientOptions options = with_key();
  options.default_tenant = std::nullopt;
  EXPECT_FALSE(read(options).default_tenant);
  EXPECT_EQ(refusal_after([](ClientOptions& changed) { changed.default_tenant = "\xFF"; }),
            "ClientOptions::default_tenant is not valid UTF-8");
}

TEST(SettingsTest, ChecksTheContext) {
  ClientOptions good = with_key();
  good.context = {{"site", "north"}, {"level", 1e300}};
  EXPECT_EQ(read(good).context, good.context);

  EXPECT_EQ(refusal_after([](ClientOptions& options) {
              options.context = {{"site", JsonObject{{"name", "hidden\xFF"}}}};
            }),
            "ClientOptions: context.site.name is not valid UTF-8");
  Json deep;
  for (int level = 0; level < 200; ++level) deep = JsonArray{deep};
  EXPECT_THAT(refusal_after([&](ClientOptions& options) { options.context = {{"site", deep}}; }),
              StartsWith("ClientOptions: context is too deep. At most 200 levels"));
}

TEST(SettingsTest, ReadsTheUserAndThePasswordOfAProxy) {
  ClientOptions options = with_key();
  options.proxy = "http://us%2Der:p%40ss%3Aw@proxy.test:3128/";
  const Settings settings = read(options);
  EXPECT_EQ(settings.proxy, "http://us%2Der:p%40ss%3Aw@proxy.test:3128");
  EXPECT_THAT(settings.secrets, ElementsAre("permit_key_a", "us-er", "p@ss:w"));

  EXPECT_FALSE(settings.has_https_proxy);

  options.proxy = "HTTPS://user@proxy.test";
  EXPECT_TRUE(read(options).has_https_proxy);
  EXPECT_THAT(read(options).secrets, ElementsAre("permit_key_a", "user"));
  options.proxy = "http://127.0.0.1:3128";
  EXPECT_THAT(read(options).secrets, ElementsAre("permit_key_a"));
}

TEST(SettingsTest, RefusesAProxyThatIsNoServer) {
  for (const char* proxy :
       {"proxy.test:3128", "socks5://hidden@proxy.test", "http://", "http://hidden@",
        "http://hidden:p@ss@proxy.test", "http://hidden:p%4@proxy.test",
        "http://hidden:p%zz@proxy.test", "http://hidden:a%0Ab@proxy.test",
        "http://hidden:p/ss@proxy.test", "http://proxy.test/hidden", "http://proxy.test?hidden",
        "http://proxy.test#hidden", "http://hidden:p ss@proxy.test", "http://proxy.test:0"}) {
    EXPECT_THAT(refusal_after([&](ClientOptions& options) { options.proxy = proxy; }),
                AllOf(StartsWith("ClientOptions::proxy "), Not(HasSubstr("hidden"))))
        << proxy;
  }
}

TEST(SettingsTest, OpensTheFileOfTheCertificates) {
  const std::filesystem::path folder = testing::TempDir();
  const std::string file = (folder / "permit_settings_test.pem").string();
  std::ofstream(file) << "a certificate";
  ClientOptions options = with_key();
  options.ca_file = file;
  EXPECT_THAT(read(options).ca_file, Optional(file));

  for (const std::string& path : {file + ".missing", folder.string()}) {
    options.ca_file = path;
    EXPECT_EQ(refusal(options), "ClientOptions::ca_file cannot be read, or is empty") << path;
  }
  std::filesystem::remove(file);
}

TEST(SettingsTest, WarnsAboutAKeyInTheClear) {
  ClientOptions options = with_key();
  options.api_url = "http://api.test";
  EXPECT_THAT(read(options).warnings,
              ElementsAre(AllOf(HasSubstr("http:"), HasSubstr("https:"), Not(HasSubstr("_a")))));
  options.api_url = "http://127.0.0.1:1";
  EXPECT_THAT(read(options).warnings, IsEmpty());
}

TEST(SettingsTest, WarnsAboutFactsThroughTheCloudPdp) {
  ClientOptions options = with_key();
  options.pdp_url = "https://cloudpdp.api.permit.io";
  EXPECT_THAT(read(options).warnings, IsEmpty());
  options.facts_via_pdp = true;
  EXPECT_THAT(read(options).warnings, ElementsAre(HasSubstr("facts_via_pdp")));
}

TEST(SettingsTest, ReadsTheVariablesOfTheProcess) {
  EXPECT_FALSE(detail::read_variable("PERMIT_NO_SUCH_VARIABLE_FOR_SURE"));
  EXPECT_TRUE(detail::read_variable("PATH"));
}

}  // namespace
}  // namespace permit::test
