// Measures the transport with many callers, without retries. docs/http-client.md has the results.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <deque>
#include <exception>
#include <functional>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "core/curl_transport.h"
#include "support/stub_server.h"

namespace permit::test {
namespace {

using namespace std::chrono_literals;
using detail::CurlTransport;
using detail::Deadline;
using detail::HttpRequest;
using detail::NoReply;
using detail::TransportSettings;
using Duration = Deadline::Clock::duration;

constexpr const char* allow = R"({"allow":true})";

double in_ms(Duration duration) {
  return std::chrono::duration<double, std::milli>(duration).count();
}

/// What some checks at the same time gave. Any thread may count.
struct Counts {
  std::atomic<int> not_sent{0};
  std::atomic<int> lost{0};
  std::atomic<int> other{0};

  [[nodiscard]] std::string text() const {
    return std::to_string(not_sent + lost + other) + " failed (not sent " +
           std::to_string(not_sent) + ", lost " + std::to_string(lost) + ", other " +
           std::to_string(other) + ")";
  }
};

/// Sends one check, and returns how long it took.
Duration check(CurlTransport& transport, const std::string& url, Counts& counts) {
  const HttpRequest request{"POST",
                            url + "/allowed",
                            {{"Authorization", "Bearer key"}, {"Content-Type", "application/json"}},
                            std::string(300, 'x')};
  const auto start = Deadline::Clock::now();
  try {
    if (transport.send(request, Deadline(30s), {}).body != allow) ++counts.other;
  } catch (const NoReply& error) {
    switch (error.cause()) {
      case NoReply::Cause::not_sent:
        ++counts.not_sent;
        break;
      case NoReply::Cause::lost:
        ++counts.lost;
        break;
      default:
        ++counts.other;
    }
  }
  return Deadline::Clock::now() - start;
}

/// Runs `action` with the numbers 0 to `callers` - 1, each in a thread, all from the same moment.
void run_at_once(std::size_t callers, const std::function<void(std::size_t)>& action) {
  std::atomic<std::size_t> ready{0};
  std::vector<std::thread> threads;
  threads.reserve(callers);
  for (std::size_t caller = 0; caller < callers; ++caller) {
    threads.emplace_back([&, caller] {
      ++ready;
      while (ready < callers) std::this_thread::yield();
      action(caller);
    });
  }
  for (std::thread& thread : threads) thread.join();
}

/// Lets each caller send 100 checks, one after the other, and prints one line.
void measure_round(const std::string& name, CurlTransport& transport, const StubServer& server,
                   std::size_t callers) {
  constexpr std::size_t checks = 100;
  const std::size_t connections_before = server.connections();
  Counts counts;
  std::vector<std::vector<Duration>> times(callers);
  const auto start = Deadline::Clock::now();
  run_at_once(callers, [&](std::size_t caller) {
    times[caller].reserve(checks);
    for (std::size_t i = 0; i < checks; ++i) {
      times[caller].push_back(check(transport, server.url(), counts));
    }
  });
  const Duration took = Deadline::Clock::now() - start;

  std::vector<Duration> all;
  for (const std::vector<Duration>& each : times) all.insert(all.end(), each.begin(), each.end());
  std::sort(all.begin(), all.end());
  std::cout << callers << " callers, " << name << ": " << all.size() << " checks, " << counts.text()
            << ", " << server.connections() - connections_before << " new connections, "
            << static_cast<double>(all.size()) * 1000 / in_ms(took) << " checks/s, p50 "
            << in_ms(all[all.size() / 2]) << " ms, p99 " << in_ms(all[all.size() * 99 / 100])
            << " ms\n";
}

void measure_reuse(std::size_t callers) {
  StubServer server;
  server.always(200, allow);
  CurlTransport transport(TransportSettings{});
  measure_round("warm-up", transport, server, callers);
  measure_round("after it", transport, server, callers);
}

/// Each caller has one idle connection. The server closes all of them, and `wait` later each caller
/// sends one check.
void measure_closed_connections(std::chrono::milliseconds wait) {
  // More at the same moment do not fit into the queue of a listening socket of macOS.
  constexpr std::size_t callers = 100;
  constexpr int rounds = 10;
  Counts counts;
  std::size_t closed = 0;
  for (int round = 0; round < rounds; ++round) {
    StubServer server;
    server.always(200, allow);
    std::deque<CurlTransport> transports;
    while (transports.size() < callers) transports.emplace_back(TransportSettings{});
    Counts warm_up;
    run_at_once(callers,
                [&](std::size_t caller) { check(transports[caller], server.url(), warm_up); });
    closed += server.connections();
    server.close_connections();
    std::this_thread::sleep_for(wait);
    run_at_once(callers,
                [&](std::size_t caller) { check(transports[caller], server.url(), counts); });
  }
  std::cout << closed << " idle connections closed, " << rounds << " times " << callers
            << " checks after " << wait.count() << " ms: " << counts.text() << "\n";
}

void measure() {
  std::cout << "libcurl " << detail::curl_features().version << "\n" << std::fixed;
  std::cout.precision(2);
  for (const std::size_t callers : {std::size_t{64}, std::size_t{200}}) {
    for (int round = 0; round < 3; ++round) measure_reuse(callers);
  }
  for (const auto wait : {0ms, 50ms}) measure_closed_connections(wait);
}

}  // namespace
}  // namespace permit::test

int main() {
  try {
    permit::test::measure();
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << "\n";
    return 1;
  }
}
