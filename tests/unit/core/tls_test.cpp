#include <curl/curl.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

#include "core/curl_transport.h"
#include "support/folder.h"
#include "support/stub_server.h"

namespace permit::test {
namespace {

/// The folder with certificates that libcurl has as its default. Empty for that of its build.
std::string& default_folder() {
  static std::string folder;
  return folder;
}

}  // namespace

/// The transport of these tests calls it in place of curl_easy_reset, see CMakeLists.txt.
extern "C" void reset_with_folder(CURL* easy) {
  curl_easy_reset(easy);
  if (default_folder().empty()) return;
  // NOLINTBEGIN(cppcoreguidelines-pro-type-vararg): libcurl has no other function for it.
  curl_easy_setopt(easy, CURLOPT_CAPATH, default_folder().c_str());
  curl_easy_setopt(easy, CURLOPT_PROXY_CAPATH, default_folder().c_str());
  // NOLINTEND(cppcoreguidelines-pro-type-vararg)
}

namespace {

using namespace std::chrono_literals;
using detail::CurlTransport;
using detail::Deadline;
using detail::HttpReply;
using detail::NoReply;
using detail::ProxyFrom;
using detail::TransportSettings;
using testing::HasSubstr;
using testing::StartsWith;

/// Starts a command of the shell. Its input stays open until end_command().
FILE* start_command(const std::string& command) {
#ifdef _WIN32
  // cmd.exe takes the first and the last quote away.
  return _popen(('"' + command + '"').c_str(), "w");
#else
  // NOLINTNEXTLINE(bugprone-command-processor,cert-env33-c): only the test writes the command.
  return popen(command.c_str(), "w");
#endif
}

/// Closes the input of the command, and waits for its end.
void end_command(FILE* input) {
#ifdef _WIN32
  _pclose(input);
#else
  pclose(input);
#endif
}

/// tls_server.py with an own certificate for one name. It closes the connection after each reply,
/// although the reply does not say so.
class TlsServer {
 public:
  /// `name` is such as `IP:127.0.0.1`. libcurl finds a certificate to trust by its `subject`.
  explicit TlsServer(const std::string& name, const std::string& subject = "test")
      : input_(start_command(quoted(PERMIT_PYTHON) + ' ' + quoted(PERMIT_TLS_SERVER) + ' ' +
                             quoted(PERMIT_OPENSSL) + ' ' + quoted(folder_.path().string()) + ' ' +
                             quoted(name) + ' ' + quoted(subject)),
               end_command),
        port_(wait_for_port()) {}

  [[nodiscard]] int port() const { return port_; }
  [[nodiscard]] std::string certificate() const { return folder_.file("certificate"); }
  /// Returns a folder that has only the certificate, under the name that libcurl looks for.
  [[nodiscard]] std::string trusted() const { return folder_.file("trusted"); }
  [[nodiscard]] HttpReply get(CurlTransport& transport, const std::string& host) const {
    const std::string url = "https://" + host + ":" + std::to_string(port_) + "/reply";
    return transport.send({"GET", url, {{"Authorization", "Bearer secret-key"}}}, Deadline(10s),
                          {});
  }

 private:
  static std::string quoted(const std::string& text) { return '"' + text + '"'; }

  [[nodiscard]] int wait_for_port() const {
    for (const Deadline start(30s); !start.passed(); std::this_thread::sleep_for(10ms)) {
      int port = 0;
      if (std::ifstream(folder_.file("port")) >> port) return port;
    }
    throw std::runtime_error("tls_server.py does not start");
  }

  Folder folder_{};
  std::unique_ptr<FILE, void (*)(FILE*)> input_;
  int port_;
};

std::string reason_of_no_reply(const TlsServer& server, const TransportSettings& settings,
                               const std::string& host = "127.0.0.1") {
  CurlTransport transport(settings);
  try {
    static_cast<void>(server.get(transport, host));
  } catch (const NoReply& error) {
    EXPECT_EQ(error.cause(), NoReply::Cause::not_sent);
    return error.what();
  }
  return "there was a reply";
}

TEST(TlsTest, TrustsOnlyTheCertificatesOfTheFile) {
  const TlsServer server("IP:127.0.0.1");
  const std::string hint = "ClientOptions::ca_file";
  EXPECT_THAT(reason_of_no_reply(server, {}), HasSubstr(hint));
  CurlTransport transport({ProxyFrom::nowhere, "", server.certificate()});
  EXPECT_EQ(server.get(transport, "127.0.0.1").body, "{}");

  const TlsServer other("IP:127.0.0.1");
  EXPECT_THAT(reason_of_no_reply(other, {ProxyFrom::nowhere, "", server.certificate()}),
              HasSubstr(hint));
}

TEST(TlsTest, RefusesTheCertificateOfAnotherName) {
  const TlsServer server("DNS:other.test");
  EXPECT_THAT(reason_of_no_reply(server, {ProxyFrom::nowhere, "", server.certificate()}),
              HasSubstr("ca_file"));
}

TEST(TlsTest, AFileWithoutACertificateIsNamed) {
  const TlsServer server("IP:127.0.0.1");
  const Folder folder;
  const std::string file = folder.file("empty");
  std::ofstream(file) << "no certificate";
  EXPECT_THAT(reason_of_no_reply(server, {ProxyFrom::nowhere, "", file}), HasSubstr("ca_file"));
}

TEST(TlsTest, AProxySeesNeitherTheKeyNorGivesItsOwnHeaders) {
  const TlsServer server("IP:127.0.0.1");
  StubServer proxy;
  proxy.then_tunnel(server.port(), {{"X-Request-ID", "of the proxy"}, {"Retry-After", "9"}});
  CurlTransport transport({ProxyFrom::code, proxy.url(), server.certificate()});
  const HttpReply reply = server.get(transport, "127.0.0.1");
  EXPECT_EQ(reply.status, 200);
  EXPECT_EQ(reply.body, "{}");
  EXPECT_FALSE(reply.request_id);
  EXPECT_FALSE(reply.retry_after);
  const Received request = proxy.only_request();
  EXPECT_THAT(request.line, StartsWith("CONNECT 127.0.0.1:"));
  EXPECT_EQ(request.header("Authorization"), "");
}

// The TLS library of Windows reads no folder with certificates, and Windows has no SIGPIPE.
#ifndef _WIN32
/// As long as it lives, libcurl trusts the certificate of one server by default, as that of many
/// systems trusts those in a folder.
class DefaultFolder {
 public:
  explicit DefaultFolder(const TlsServer& server) { default_folder() = server.trusted(); }
  DefaultFolder(const DefaultFolder&) = delete;
  DefaultFolder& operator=(const DefaultFolder&) = delete;
  ~DefaultFolder() { default_folder().clear(); }
};

TEST(TlsTest, TheFileReplacesTheDefaultFolder) {
  const TlsServer server("IP:127.0.0.1");
  const DefaultFolder folder(server);
  EXPECT_EQ(reason_of_no_reply(server, {}), "there was a reply");

  const TlsServer other("IP:127.0.0.1", "other");
  EXPECT_THAT(reason_of_no_reply(server, {ProxyFrom::nowhere, "", other.certificate()}),
              HasSubstr("ca_file"));
  if (!detail::curl_features().has_https_proxy) return;
  const std::string proxy = "https://127.0.0.1:" + std::to_string(server.port());
  EXPECT_THAT(reason_of_no_reply(other, {ProxyFrom::code, proxy, other.certificate()}),
              HasSubstr("ca_file"));
}

/// Returns the exit code of a process that keeps the default action of SIGPIPE. libcurl can find
/// out only when it sends the next request that the server closed the connection.
int call_after_the_server_closed() {
  static_cast<void>(signal(SIGPIPE, SIG_DFL));
  const TlsServer server("IP:127.0.0.1");
  CurlTransport transport({ProxyFrom::nowhere, "", server.certificate()});
  for (int call = 0; call < 3; ++call) {
    try {
      if (server.get(transport, "127.0.0.1").status != 200) return 1;
    } catch (const NoReply& error) {
      if (call == 0 || error.cause() != NoReply::Cause::lost) return 2;
    }
    std::this_thread::sleep_for(100ms);
  }
  return 0;
}

TEST(TlsDeathTest, AConnectionThatTheServerClosedRaisesNoSignal) {
  GTEST_FLAG_SET(death_test_style, "threadsafe");
  // NOLINTNEXTLINE(concurrency-mt-unsafe): the process has no other thread now.
  EXPECT_EXIT(std::exit(call_after_the_server_closed()), testing::ExitedWithCode(0), "");
}
#endif

}  // namespace
}  // namespace permit::test
