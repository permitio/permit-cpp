// Reads the wire cases of api-specs/conformance, and plays them with the stub server of the kit.
#ifndef PERMIT_TESTS_CONFORMANCE_CASES_H
#define PERMIT_TESTS_CONFORMANCE_CASES_H

#include <curl/curl.h>

#include <filesystem>
#include <memory>
#include <nlohmann/json.hpp>
#include <ostream>
#include <string>
#include <vector>

namespace permit::test {

/// One case, as the parameter of a test.
struct Case {
  std::string id;
  /// The texts of the mark `$secret`, which the cases of a file share.
  std::shared_ptr<const nlohmann::json> secrets;

  friend std::ostream& operator<<(std::ostream& out, const Case& wire_case) {
    return out << wire_case.id;
  }
};

/// Reads the cases of every file of a folder. Throws std::runtime_error if there is none, and for a
/// file of another format.
std::vector<Case> read_cases(const std::filesystem::path& folder);

/// Returns the ID of a case with `_` for each character that the name of a test cannot have.
std::string name_of_test(std::string id);

/// The stub server of the kit. It plays the API and the PDP, and compares.
class Stub {
 public:
  /// Takes the line that the server prints when it is ready.
  explicit Stub(const std::string& ready_line);

  [[nodiscard]] const std::string& api() const noexcept { return api_; }
  [[nodiscard]] const std::string& pdp() const noexcept { return pdp_; }
  /// Prepares the replies of a case, and returns the case.
  [[nodiscard]] nlohmann::json load(const std::string& id);
  /// Returns each problem of the result, and of the requests that came since load().
  [[nodiscard]] std::vector<std::string> judge(const nlohmann::json& result);

 private:
  struct End {
    void operator()(CURL* curl) const { curl_easy_cleanup(curl); }
  };

  [[nodiscard]] nlohmann::json post(const std::string& command, const nlohmann::json& body);

  std::string api_;
  std::string pdp_;
  std::string control_;
  /// One handle for all commands, so that they share a connection.
  std::unique_ptr<CURL, End> curl_;
};

/// Makes the call of a case, and returns its result in the form that Stub::judge takes. Throws
/// UsageError for a name in the case that nobody knows or reads.
nlohmann::json play(const nlohmann::json& wire_case, const nlohmann::json& secrets,
                    const Stub& stub);

}  // namespace permit::test

#endif  // PERMIT_TESTS_CONFORMANCE_CASES_H
