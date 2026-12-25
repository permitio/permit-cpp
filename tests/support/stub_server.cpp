#include "support/stub_server.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <iterator>
#include <list>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>
#include <utility>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace permit::test {
namespace {

using namespace std::chrono_literals;

#ifdef _WIN32
using Handle = SOCKET;
using Size = int;
constexpr Handle no_handle = INVALID_SOCKET;
constexpr int send_flags = 0;

void close_handle(Handle handle) { closesocket(handle); }
int poll_all(std::vector<pollfd>& all) {
  return WSAPoll(all.data(), static_cast<ULONG>(all.size()), -1);
}
void do_not_block(Handle handle) {
  u_long on = 1;
  ioctlsocket(handle, FIONBIO, &on);
}
bool would_block() { return WSAGetLastError() == WSAEWOULDBLOCK; }

struct WinSock {
  WinSock() {
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) throw std::runtime_error("WSAStartup failed");
  }
};
void start_sockets() { static const WinSock once; }
#else
using Handle = int;
using Size = std::size_t;
constexpr Handle no_handle = -1;
#ifdef MSG_NOSIGNAL
constexpr int send_flags = MSG_NOSIGNAL;
#else
constexpr int send_flags = 0;
#endif

void close_handle(Handle handle) { close(handle); }
int poll_all(std::vector<pollfd>& all) {
  return poll(all.data(), static_cast<nfds_t>(all.size()), -1);
}
void do_not_block(Handle handle) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): POSIX has no other function for it.
  fcntl(handle, F_SETFL, O_NONBLOCK);
}
bool would_block() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
void start_sockets() {}
#endif

sockaddr_in local_address(int port) {
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  address.sin_port = htons(static_cast<std::uint16_t>(port));
  return address;
}

void connect_to(Handle handle, int port) {
  const sockaddr_in address = local_address(port);
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): as the socket API wants it.
  const auto* const any = reinterpret_cast<const sockaddr*>(&address);
  if (connect(handle, any, sizeof address) != 0) {
    throw std::runtime_error("127.0.0.1 does not take a connection");
  }
}

/// Owns a socket that never blocks.
class Socket {
 public:
  explicit Socket(Handle handle) : handle_(handle) {
    if (handle_ == no_handle) throw std::runtime_error("no socket is left");
    do_not_block(handle_);
#ifdef SO_NOSIGPIPE
    const int on = 1;
    setsockopt(handle_, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
#endif
  }
  Socket(const Socket&) = delete;
  Socket& operator=(const Socket&) = delete;
  ~Socket() { close_handle(handle_); }

  [[nodiscard]] Handle handle() const { return handle_; }

  /// Takes a free port of 127.0.0.1 and returns its number.
  int bind_to_free_port() const {
    sockaddr_in address = local_address(0);
    socklen_t size = sizeof address;
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): as the socket API wants it.
    auto* const any = reinterpret_cast<sockaddr*>(&address);
    if (bind(handle_, any, size) != 0 || getsockname(handle_, any, &size) != 0) {
      throw std::runtime_error("no port of 127.0.0.1 is free");
    }
    return ntohs(address.sin_port);
  }

 private:
  Handle handle_;
};

/// Wakes the thread of the server: a UDP socket that sends to itself, because the poll of Windows
/// takes only sockets.
class Alarm {
 public:
  Alarm() { connect_to(socket_.handle(), socket_.bind_to_free_port()); }
  void ring() const { send(socket_.handle(), "x", 1, send_flags); }
  void stop() const {
    char byte = 0;
    while (recv(socket_.handle(), &byte, 1, 0) > 0) {
    }
  }
  [[nodiscard]] Handle handle() const { return socket_.handle(); }

 private:
  Socket socket_{socket(AF_INET, SOCK_DGRAM, 0)};
};

char to_lower(char character) {
  return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a')
                                              : character;
}

bool is_same_name(std::string_view left, std::string_view right) {
  return std::equal(left.begin(), left.end(), right.begin(), right.end(),
                    [](char a, char b) { return to_lower(a) == to_lower(b); });
}

/// Takes the text before `end` from the start of `text`, and `end` too.
std::string take_until(std::string& text, std::string_view end) {
  const std::size_t size = std::min(text.find(end), text.size());
  std::string taken = text.substr(0, size);
  text = text.substr(std::min(size + end.size(), text.size()));
  return taken;
}

/// Takes one whole request from the start of what a connection sent, or nothing if a part of it is
/// still missing.
std::optional<Received> take_request(std::string& input) {
  const std::size_t end = input.find("\r\n\r\n");
  if (end == std::string::npos) return std::nullopt;
  std::string head = input.substr(0, end);
  Received request;
  request.version = take_until(head, "\r\n");
  const std::size_t end_of_line = request.version.rfind(' ');
  request.line = request.version.substr(0, end_of_line);
  request.version.erase(0, end_of_line + 1);
  while (!head.empty()) {
    std::string line = take_until(head, "\r\n");
    const std::string name = take_until(line, ":");
    request.headers.emplace_back(name,
                                 line.substr(std::min(line.find_first_not_of(' '), line.size())));
  }
  const std::string length = request.header("Content-Length");
  const std::size_t body = length.empty() ? 0 : std::stoul(length);
  if (input.size() < end + 4 + body) return std::nullopt;
  request.body = input.substr(end + 4, body);
  input = input.substr(end + 4 + body);
  return request;
}

/// What the server does with one request.
struct Step {
  std::string bytes{};
  bool closes = false;
  /// The port of the other end of a tunnel, or 0.
  int tunnel = 0;
  bool stops_listening = false;
};

std::string head_of(int status, const HeaderList& headers) {
  std::string head = "HTTP/1.1 " + std::to_string(status) + " Status\r\n";
  for (const auto& [name, value] : headers) {
    head.append(name).append(": ").append(value).append("\r\n");
  }
  return head;
}

std::string reply_of(int status, const std::string& body, const HeaderList& headers) {
  std::string bytes = head_of(status, headers);
  if (status == 204 || status == 304) return bytes + "\r\n";
  bytes.append("Content-Length: ").append(std::to_string(body.size())).append("\r\n\r\n");
  return bytes + body;
}

struct Connection {
  Connection(Handle handle, std::size_t its_number) : socket(handle), number(its_number) {}

  [[nodiscard]] short events() const {
    return static_cast<short>(output.empty() && !closes ? POLLIN : POLLIN | POLLOUT);
  }

  Socket socket;
  /// 0 for the way out of a tunnel.
  std::size_t number;
  std::string input{};
  std::string output{};
  std::size_t sent = 0;
  /// After the output.
  bool closes = false;
  /// The other side of a tunnel.
  Connection* other = nullptr;
};

/// What the thread of the server and the test share.
struct State {
  std::deque<Step> steps{};
  std::optional<Step> last_step{};
  std::vector<Received> requests{};
  std::vector<std::string> surprises{};
  std::size_t accepted = 0;
  std::size_t open = 0;
  bool closes_all = false;
  bool stops = false;
};

}  // namespace

std::string Received::header(std::string_view name) const {
  for (const auto& [found, value] : headers) {
    if (is_same_name(found, name)) return value;
  }
  return {};
}

std::ostream& operator<<(std::ostream& out, const Received& request) {
  out << request.line;
  if (!request.body.empty()) out << " with " << request.body;
  return out;
}

class StubServer::Loop {
 public:
  Loop() : port_(listener_->bind_to_free_port()) {
    constexpr int waiting_connections = 1024;
    if (listen(listener_->handle(), waiting_connections) != 0) {
      throw std::runtime_error("the stub server cannot listen");
    }
    thread_ = std::thread([this] { run(); });
  }
  Loop(const Loop&) = delete;
  Loop& operator=(const Loop&) = delete;
  // NOLINTNEXTLINE(bugprone-exception-escape): as for the server.
  ~Loop() {
    change([](State& state) { state.stops = true; });
    thread_.join();
  }

  [[nodiscard]] int port() const { return port_; }

  /// Copies one part of the state.
  template <class Part>
  [[nodiscard]] Part get(Part State::* part) {
    const std::scoped_lock hold(mutex_);
    return state_.*part;
  }
  /// Changes the state and wakes the thread.
  void change(const std::function<void(State&)>& action) {
    {
      const std::scoped_lock hold(mutex_);
      action(state_);
    }
    alarm_.ring();
  }
  void plan(Step step) {
    change([&](State& state) { state.steps.push_back(std::move(step)); });
  }
  /// Waits until `ready` returns true.
  [[nodiscard]] bool wait(const std::function<bool(const State&)>& ready) {
    std::unique_lock<std::mutex> hold(mutex_);
    return changed_.wait_for(hold, 10s, [&] { return ready(state_); });
  }

 private:
  void run() {
    while (true) {
      std::vector<pollfd> all;
      all.push_back({alarm_.handle(), POLLIN, 0});
      // A poll leaves out an entry without a socket.
      all.push_back({listener_ ? listener_->handle() : no_handle, POLLIN, 0});
      for (const Connection& connection : connections_) {
        all.push_back({connection.socket.handle(), connection.events(), 0});
      }
      if (poll_all(all) < 0) continue;
      alarm_.stop();
      if (!obey()) return;

      serve_all(all);
      if (all.at(1).revents != 0) accept_all();
      report([this](State& state) {
        state.open = static_cast<std::size_t>(
            std::count_if(connections_.begin(), connections_.end(),
                          [](const Connection& each) { return each.number != 0; }));
      });
    }
  }

  void serve_all(const std::vector<pollfd>& all) {
    // Since the poll, all connections may be gone, and a tunnel can add one at the end.
    auto connection = connections_.begin();
    for (std::size_t index = 2; index < all.size() && connection != connections_.end(); ++index) {
      const auto next = std::next(connection);
      if (all.at(index).revents != 0 && !serve(*connection)) {
        if (connection->other != nullptr) {
          connection->other->closes = true;
          connection->other->other = nullptr;
        }
        connections_.erase(connection);
      }
      connection = next;
    }
  }

  /// Does what the test asked for. Returns false to end.
  bool obey() {
    const std::scoped_lock hold(mutex_);
    if (state_.closes_all) connections_.clear();
    state_.closes_all = false;
    return !state_.stops;
  }

  void report(const std::function<void(State&)>& action) {
    {
      const std::scoped_lock hold(mutex_);
      action(state_);
    }
    changed_.notify_all();
  }

  void accept_all() {
    while (listener_) {
      const Handle handle = accept(listener_->handle(), nullptr, nullptr);
      if (handle == no_handle) return;
      report([&](State& state) { connections_.emplace_back(handle, ++state.accepted); });
    }
  }

  /// Reads and writes as much as it can. Returns false if the connection ends.
  bool serve(Connection& connection) {
    const bool is_open = read(connection);
    if (connection.other != nullptr) {
      connection.other->output += std::exchange(connection.input, "");
    } else {
      answer(connection);
    }
    return write(connection) && is_open;
  }

  /// Returns false if nothing more can come.
  static bool read(Connection& connection) {
    std::array<char, 65536> buffer{};
    while (true) {
      const auto size =
          recv(connection.socket.handle(), buffer.data(), static_cast<Size>(buffer.size()), 0);
      if (size < 0) return would_block();
      if (size == 0) return false;
      connection.input.append(buffer.data(), static_cast<std::size_t>(size));
    }
  }

  void answer(Connection& connection) {
    while (std::optional<Received> request = take_request(connection.input)) {
      request->connection = connection.number;
      const Step step = next_step(*std::move(request));
      connection.output += step.bytes;
      connection.closes = connection.closes || step.closes;
      if (step.stops_listening) listener_.reset();
      if (step.tunnel != 0) {
        const Handle way_out = socket(AF_INET, SOCK_STREAM, 0);
        connect_to(way_out, step.tunnel);
        connection.other = &connections_.emplace_back(way_out, 0);
        connection.other->other = &connection;
      }
    }
  }

  /// Returns false if the connection broke, or if it closes after its output.
  static bool write(Connection& connection) {
    while (connection.sent < connection.output.size()) {
      const std::string_view rest = std::string_view(connection.output).substr(connection.sent);
      const auto size =
          send(connection.socket.handle(), rest.data(), static_cast<Size>(rest.size()), send_flags);
      if (size < 0) return would_block();
      connection.sent += static_cast<std::size_t>(size);
    }
    connection.output.clear();
    connection.sent = 0;
    return !connection.closes;
  }

  Step next_step(Received request) {
    Step step;
    report([&](State& state) {
      if (!state.steps.empty()) {
        step = std::move(state.steps.front());
        state.steps.pop_front();
      } else if (state.last_step) {
        step = *state.last_step;
      } else {
        state.surprises.push_back(request.line);
        step.bytes = reply_of(500, "the test has no step for this request", {});
      }
      state.requests.push_back(std::move(request));
    });
    return step;
  }

  Alarm alarm_{};
  std::optional<Socket> listener_{std::in_place, socket(AF_INET, SOCK_STREAM, 0)};
  int port_;
  std::mutex mutex_{};
  std::condition_variable changed_{};
  /// The mutex guards it.
  State state_{};
  /// Only the thread uses them.
  std::list<Connection> connections_{};
  std::thread thread_{};
};

StubServer::StubServer() {
  start_sockets();
  loop_ = std::make_unique<Loop>();
}

// Nothing in it throws, except if no memory is left, and that ends a test program anyway.
// NOLINTNEXTLINE(bugprone-exception-escape)
StubServer::~StubServer() {
  for (const std::string& line : loop_->get(&State::surprises)) {
    ADD_FAILURE() << "the stub server has no step for " << line;
  }
}

StubServer& StubServer::then(int status, const std::string& body, const HeaderList& headers) {
  return then_raw(reply_of(status, body, headers));
}
StubServer& StubServer::then_raw(std::string bytes) {
  loop_->plan({std::move(bytes)});
  return *this;
}
StubServer& StubServer::then_close_after_reply() {
  loop_->plan({reply_of(200, "{}", {}), true});
  return *this;
}
StubServer& StubServer::then_drop() {
  loop_->plan({"", true});
  return *this;
}
StubServer& StubServer::then_leave() {
  loop_->plan({"", true, 0, true});
  return *this;
}
StubServer& StubServer::then_cut() {
  loop_->plan({"HTTP/1.1 200 OK\r\nContent-Length: 100\r\n\r\n{\"key\":", true});
  return *this;
}
StubServer& StubServer::then_stall() { return then_raw(""); }
StubServer& StubServer::then_tunnel(int port, const HeaderList& headers) {
  // The reply to a CONNECT has no body.
  loop_->plan({head_of(200, headers) + "\r\n", false, port});
  return *this;
}
StubServer& StubServer::always(int status, const std::string& body) {
  loop_->change([&](State& state) { state.last_step = Step{reply_of(status, body, {}), false}; });
  return *this;
}

std::string StubServer::url() const { return "http://" + address(); }
std::string StubServer::address() const { return "127.0.0.1:" + std::to_string(loop_->port()); }

std::vector<Received> StubServer::requests() const { return loop_->get(&State::requests); }
Received StubServer::only_request() const {
  const std::vector<Received> all = requests();
  EXPECT_EQ(all.size(), 1U) << "requests of the stub server";
  return all.empty() ? Received{} : all.front();
}
std::size_t StubServer::connections() const { return loop_->get(&State::accepted); }

void StubServer::wait_for_requests(std::size_t count) const {
  EXPECT_TRUE(loop_->wait([&](const State& state) { return state.requests.size() >= count; }))
      << "fewer than " << count << " requests came";
}
void StubServer::wait_for_open_connections(std::size_t count) const {
  EXPECT_TRUE(loop_->wait([&](const State& state) { return state.open == count; }))
      << "the number of open connections did not become " << count;
}
void StubServer::close_connections() {
  loop_->change([](State& state) { state.closes_all = true; });
  wait_for_open_connections(0);
}

}  // namespace permit::test
