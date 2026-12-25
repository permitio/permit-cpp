#ifndef PERMIT_TESTS_SUPPORT_STUB_SERVER_H
#define PERMIT_TESTS_SUPPORT_STUB_SERVER_H

#include <cstddef>
#include <memory>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace permit::test {

using HeaderList = std::vector<std::pair<std::string, std::string>>;

/// A request as it arrived.
struct Received {
  /// Such as `GET /v2/users?page=1`.
  std::string line{};
  /// Such as `HTTP/1.1`.
  std::string version{};
  HeaderList headers{};
  std::string body{};
  /// The number of its connection, from 1.
  std::size_t connection = 0;

  /// Returns the value of a header in any case, or an empty text.
  [[nodiscard]] std::string header(std::string_view name) const;
};

/// Prints the line and the body, for the message of a test that fails.
std::ostream& operator<<(std::ostream& out, const Received& request);

/// An HTTP server on 127.0.0.1 with a free port and an own thread. Each request takes the next step
/// of the plan, whatever its connection is. A request without a step fails the test.
///
/// It also plays a proxy: a CONNECT, or a request with a whole URL, is a request like any other.
class StubServer {
 public:
  StubServer();
  StubServer(const StubServer&) = delete;
  StubServer& operator=(const StubServer&) = delete;
  /// Fails the test if a request came without a step.
  ~StubServer();

  /// Replies, and keeps the connection.
  StubServer& then(int status, const std::string& body = "{}", const HeaderList& headers = {});
  /// Sends these bytes as they are, and keeps the connection.
  StubServer& then_raw(std::string bytes);
  /// Replies with status 200, and closes the connection without a word about it.
  StubServer& then_close_after_reply();
  /// Closes the connection without a reply.
  StubServer& then_drop();
  /// Takes no new connection from now on, and then closes this one without a reply, as a server
  /// that restarts.
  StubServer& then_leave();
  /// Sends only a part of a body, and closes the connection.
  StubServer& then_cut();
  /// Never replies. The connection stays open.
  StubServer& then_stall();
  /// Replies to a CONNECT, and is then a tunnel to this port of 127.0.0.1.
  StubServer& then_tunnel(int port, const HeaderList& headers = {});
  /// Replies in this way to each request that comes after the plan.
  StubServer& always(int status, const std::string& body = "{}");

  /// Such as `http://127.0.0.1:50123`.
  [[nodiscard]] std::string url() const;
  /// Such as `127.0.0.1:50123`.
  [[nodiscard]] std::string address() const;

  /// The requests until now. A request is there before its reply.
  [[nodiscard]] std::vector<Received> requests() const;
  /// Returns the one request, and fails the test if there is another number of them.
  [[nodiscard]] Received only_request() const;
  /// How many connections came until now.
  [[nodiscard]] std::size_t connections() const;

  /// Waits until this many requests came. Fails the test after 10 seconds.
  void wait_for_requests(std::size_t count) const;
  /// Waits until this many connections are open. Fails the test after 10 seconds.
  void wait_for_open_connections(std::size_t count) const;
  /// Closes every connection, as a server does with those that are idle for too long.
  void close_connections();

 private:
  class Loop;

  std::unique_ptr<Loop> loop_;
};

}  // namespace permit::test

#endif  // PERMIT_TESTS_SUPPORT_STUB_SERVER_H
