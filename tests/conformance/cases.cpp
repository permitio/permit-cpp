#include "conformance/cases.h"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <fstream>
#include <optional>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "conformance/dispatcher.h"
#include "conformance/values.h"

namespace permit::test {
namespace {

using nlohmann::json;

/// Throws UsageError if an object has another name than these.
void require_known(const json& object, const std::set<std::string>& names,
                   const std::string& owner) {
  for (const auto& member : object.items()) {
    if (names.count(member.key()) == 0) {
      throw UsageError(owner + " has the unknown key " + member.key());
    }
  }
}

json read_file(const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) throw std::runtime_error("cannot read " + path.string());
  json contents = json::parse(file);
  require_known(contents, {"format", "about", "secrets", "reasons", "defaults", "cases"},
                path.string());
  if (contents.at("format") != 1) {
    throw std::runtime_error(path.string() + " has the unknown format " +
                             contents.at("format").dump());
  }
  return contents;
}

/// Puts the text in the place of each mark `$secret`, but not in an object of the caller.
json with_secrets(const json& value, const json& secrets) {
  if (!value.is_structured()) return value;
  if (value.is_object() && value.size() == 1) {
    if (value.contains("$data")) return value;
    if (value.contains("$secret")) {
      const auto name = value.at("$secret").get<std::string>();
      if (!secrets.contains(name)) throw UsageError("the file has no secret " + name);
      return secrets.at(name);
    }
  }
  json copy = value;
  for (json& member : copy) member = with_secrets(member, secrets);
  return copy;
}

std::size_t append(const char* bytes, std::size_t size, std::size_t count, void* text) {
  static_cast<std::string*>(text)->append(bytes, size * count);
  return size * count;
}

template <class Value>
void set(CURL* curl, CURLoption option, Value value) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): libcurl has no other function for it.
  const CURLcode result = curl_easy_setopt(curl, option, value);
  if (result != CURLE_OK) throw std::runtime_error(curl_easy_strerror(result));
}

/// The default settings of a test, with those of the case.
json settings_of(const json& wire_case, const json& secrets, const Stub& stub) {
  json settings = {
      {"api_key", secrets.at("api_key")}, {"api_url", stub.api()}, {"pdp_url", stub.pdp()}};
  if (wire_case.contains("client")) settings.update(with_secrets(wire_case.at("client"), secrets));
  return settings;
}

/// What `<<` writes for one call.
struct Shown {
  std::string result{};
  std::vector<std::string> arguments{};
};

/// Calls the method of a case, or its iterator if the case has `take`.
json call(const Dispatcher& dispatcher, const Handle& client, const json& wire_case,
          const json& args, Shown& shown) {
  const auto operation = wire_case.at("do").get<std::string>();
  if (!wire_case.contains("take")) {
    return dispatcher.dispatch(client, operation, args, &shown.result, &shown.arguments);
  }
  std::optional<std::size_t> most;
  if (const json& take = wire_case.at("take"); !take.is_null()) most = take.get<std::size_t>();
  return dispatcher.iterate(client, operation, args, most).first;
}

}  // namespace

std::vector<Case> read_cases(const std::filesystem::path& folder) {
  std::set<std::filesystem::path> files;
  for (const auto& entry : std::filesystem::directory_iterator(folder)) {
    if (entry.path().extension() == ".json") files.insert(entry.path());
  }
  std::vector<Case> cases;
  for (const std::filesystem::path& path : files) {
    const json contents = read_file(path);
    const auto secrets = std::make_shared<const json>(contents.at("secrets"));
    for (const json& each : contents.at("cases")) {
      cases.push_back(Case{each.at("id").get<std::string>(), secrets});
    }
  }
  if (cases.empty()) throw std::runtime_error("there is no case in " + folder.string());
  return cases;
}

std::string name_of_test(std::string id) {
  const auto is_taken = [](char letter) {
    return (letter >= '0' && letter <= '9') || (letter >= 'A' && letter <= 'Z') ||
           (letter >= 'a' && letter <= 'z');
  };
  std::replace_if(id.begin(), id.end(), [&](char letter) { return !is_taken(letter); }, '_');
  return id;
}

Stub::Stub(const std::string& ready_line) : curl_(curl_easy_init()) {
  const json addresses = json::parse(ready_line);
  api_ = addresses.at("api").get<std::string>();
  pdp_ = addresses.at("pdp").get<std::string>();
  control_ = addresses.at("control").get<std::string>();
  if (curl_ == nullptr) throw std::runtime_error("libcurl does not start");
}

json Stub::load(const std::string& id) { return post("/case", {{"id", id}}); }

std::vector<std::string> Stub::judge(const json& result) {
  return post("/verdict", result).at("problems").get<std::vector<std::string>>();
}

json Stub::post(const std::string& command, const json& body) {
  const std::string url = control_ + command;
  // The SDK must not write a text that is no UTF-8. If it does, the comparison shows it.
  const std::string text = body.dump(-1, ' ', false, json::error_handler_t::replace);
  std::string reply;
  set(curl_.get(), CURLOPT_URL, url.c_str());
  set(curl_.get(), CURLOPT_PROXY, "");
  set(curl_.get(), CURLOPT_TIMEOUT, 30L);
  set(curl_.get(), CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(text.size()));
  set(curl_.get(), CURLOPT_POSTFIELDS, text.c_str());
  set(curl_.get(), CURLOPT_WRITEFUNCTION, &append);
  set(curl_.get(), CURLOPT_WRITEDATA, &reply);
  const CURLcode result = curl_easy_perform(curl_.get());
  if (result != CURLE_OK) {
    throw std::runtime_error("the stub server does not answer to " + url + ": " +
                             curl_easy_strerror(result));
  }
  long status = 0;
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): libcurl has no other function for it.
  curl_easy_getinfo(curl_.get(), CURLINFO_RESPONSE_CODE, &status);
  if (status != 200) {
    throw std::runtime_error("the stub server refuses " + command + ": " + std::to_string(status) +
                             " " + reply);
  }
  return json::parse(reply);
}

json play(const json& wire_case, const json& secrets, const Stub& stub) {
  require_known(wire_case,
                {"id", "operation", "do", "about", "client", "derive", "repeat", "take", "args",
                 "request", "reply", "ok", "fail", "hides", "may_skip"},
                "the case");

  // Everything that a user of the SDK could print.
  std::vector<std::string> texts;
  const Dispatcher dispatcher(
      [&texts](LogLevel, std::string_view line) { texts.emplace_back(line); });
  const auto attempt = [&](const auto& step) -> json {
    try {
      return step();
    } catch (const UsageError&) {
      throw;
    } catch (const Unsupported& error) {
      return {{"unsupported", error.what()}};
    } catch (const std::exception& error) {
      texts.emplace_back(error.what());
      return {{"fail", dispatcher.failure(error, false)}};
    }
  };

  std::optional<Handle> client;
  json result = attempt([&] {
    client = dispatcher.open(settings_of(wire_case, secrets, stub));
    return json();
  });
  // The client throws the same type for a setting and for an argument.
  if (result.contains("fail") && result.at("fail").at("kind") == "invalid_argument") {
    result["fail"]["kind"] = "invalid_config";
  }
  if (client && wire_case.contains("derive")) {
    const Handle original = *client;
    client.reset();
    result = attempt([&] {
      client = dispatcher.derive(original, with_secrets(wire_case.at("derive"), secrets));
      return json();
    });
  }
  if (client) {
    texts.push_back(printed(*client));
    const json args = with_secrets(wire_case.at("args"), secrets);
    for (int left = wire_case.value("repeat", 1); left > 0; --left) {
      Shown shown;
      result = attempt(
          [&]() -> json { return {{"ok", call(dispatcher, *client, wire_case, args, shown)}}; });
      texts.push_back(shown.result);
      texts.insert(texts.end(), shown.arguments.begin(), shown.arguments.end());
    }
    client->close();
  }
  if (!result.contains("unsupported")) result["texts"] = texts;
  return result;
}

}  // namespace permit::test
