#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <array>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>

#include "core/curl_transport.h"
#include "support/stub_server.h"

namespace permit::test {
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

/// A folder that is gone after the test.
class Folder {
 public:
  Folder() {
    std::string name = (std::filesystem::temp_directory_path() / "permit-tls-XXXXXX").string();
    if (mkdtemp(name.data()) == nullptr) throw std::runtime_error("no folder for the test");
    path_ = name;
  }
  Folder(const Folder&) = delete;
  Folder& operator=(const Folder&) = delete;
  // NOLINTNEXTLINE(bugprone-exception-escape): only a lack of memory throws.
  ~Folder() {
    std::error_code ignored;
    std::filesystem::remove_all(path_, ignored);
  }
  [[nodiscard]] std::string path() const { return path_; }

 private:
  std::string path_;
};

/// `openssl s_server` with an own certificate for one name. It closes the connection after each
/// reply, although the reply does not say so.
class TlsServer {
 public:
  /// `name` is such as `IP:127.0.0.1`.
  explicit TlsServer(const std::string& name) {
    std::ofstream(folder_.path() + "/reply", std::ios::binary)
        << "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n{}";
    const std::string openssl = PERMIT_OPENSSL;
    // The shell would tell that the server was killed.
    const std::string command =
        "exec 2>/dev/null; cd '" + folder_.path() + "' && '" + openssl +
        "' req -x509 -newkey rsa:2048 -nodes -keyout key -out certificate -days 2 -subj /CN=test"
        " -addext subjectAltName=" +
        name + " && { '" + openssl +
        "' s_server -accept 127.0.0.1:0 -cert certificate -key key -HTTP &"
        " echo PID $!; wait; }";
    // NOLINTNEXTLINE(bugprone-command-processor,cert-env33-c): only the test writes the command.
    output_ = popen(command.c_str(), "r");
    if (output_ == nullptr) throw std::runtime_error("no shell for openssl");
    process_ = std::stoi(value_of("PID "));
    port_ = std::stoi(value_of("ACCEPT 127.0.0.1:"));
  }
  TlsServer(const TlsServer&) = delete;
  TlsServer& operator=(const TlsServer&) = delete;
  ~TlsServer() {
    if (process_ != 0) kill(process_, SIGKILL);
    pclose(output_);
  }

  [[nodiscard]] int port() const { return port_; }
  [[nodiscard]] std::string certificate() const { return folder_.path() + "/certificate"; }
  [[nodiscard]] HttpReply get(CurlTransport& transport, const std::string& host) const {
    const std::string url = "https://" + host + ":" + std::to_string(port_) + "/reply";
    return transport.send({"GET", url, {{"Authorization", "Bearer secret-key"}}}, Deadline(10s),
                          {});
  }

 private:
  /// Reads lines until one has this start, and returns the rest of it.
  std::string value_of(const std::string& start) {
    std::array<char, 256> line{};
    while (fgets(line.data(), static_cast<int>(line.size()), output_) != nullptr) {
      const std::string text = line.data();
      if (text.compare(0, start.size(), start) == 0) return text.substr(start.size());
    }
    throw std::runtime_error("openssl s_server does not start");
  }

  Folder folder_{};
  FILE* output_ = nullptr;
  pid_t process_ = 0;
  int port_ = 0;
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
  const std::string file = folder.path() + "/empty";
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

/// Returns the exit code of a process that keeps the default action of SIGPIPE.
int call_after_the_server_closed() {
  static_cast<void>(signal(SIGPIPE, SIG_DFL));
  const TlsServer server("IP:127.0.0.1");
  CurlTransport transport({ProxyFrom::nowhere, "", server.certificate()});
  for (int call = 0; call < 3; ++call) {
    if (server.get(transport, "127.0.0.1").status != 200) return 1;
    std::this_thread::sleep_for(100ms);
  }
  return 0;
}

TEST(TlsDeathTest, AConnectionThatTheServerClosedRaisesNoSignal) {
  GTEST_FLAG_SET(death_test_style, "threadsafe");
  // NOLINTNEXTLINE(concurrency-mt-unsafe): the process has no other thread now.
  EXPECT_EXIT(std::exit(call_after_the_server_closed()), testing::ExitedWithCode(0), "");
}

}  // namespace
}  // namespace permit::test
