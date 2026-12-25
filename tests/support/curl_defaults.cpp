#include "support/curl_defaults.h"

#include <utility>

namespace permit::test {
namespace {

std::function<void(CURL*)>& defaults() {
  static std::function<void(CURL*)> set;
  return set;
}

}  // namespace

/// The transport of the tests calls it in place of curl_easy_reset, see CMakeLists.txt.
extern "C" void reset_with_defaults(CURL* easy) {
  curl_easy_reset(easy);
  if (defaults()) defaults()(easy);
}

CurlDefaults::CurlDefaults(std::function<void(CURL*)> set) { defaults() = std::move(set); }

CurlDefaults::~CurlDefaults() { defaults() = nullptr; }

}  // namespace permit::test
