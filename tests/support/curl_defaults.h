#ifndef PERMIT_TESTS_SUPPORT_CURL_DEFAULTS_H
#define PERMIT_TESTS_SUPPORT_CURL_DEFAULTS_H

#include <curl/curl.h>
#include <functional>

namespace permit::test {

/// As long as it lives, each request of the transport starts with other defaults of libcurl. The
/// options of the SDK come after them and win. A test on Windows cannot use it.
class CurlDefaults {
 public:
  /// `set` sets options with curl_easy_setopt.
  explicit CurlDefaults(std::function<void(CURL*)> set);
  CurlDefaults(const CurlDefaults&) = delete;
  CurlDefaults& operator=(const CurlDefaults&) = delete;
  ~CurlDefaults();
};

}  // namespace permit::test

#endif  // PERMIT_TESTS_SUPPORT_CURL_DEFAULTS_H
