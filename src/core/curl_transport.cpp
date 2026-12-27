#include "core/curl_transport.h"

#include <curl/curl.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace permit::detail {
namespace {

using Cause = NoReply::Cause;
using Clock = Deadline::Clock;

constexpr std::size_t most_idle_slots = 256;
constexpr std::chrono::seconds longest_idle_time(30);
constexpr std::size_t most_bytes = std::size_t{64} << 20U;
constexpr std::size_t most_bytes_of_an_error = std::size_t{1} << 20U;

constexpr unsigned int oldest_version = 0x075700;  // 7.87.0

bool is_success(long status) { return status >= 200 && status < 300; }

/// Prepares libcurl once in this process. It is never cleaned up, because other code of the process
/// can use it too.
void start_curl() {
  static const CURLcode result = curl_global_init(CURL_GLOBAL_DEFAULT);
  if (result != CURLE_OK) {
    throw std::logic_error(std::string("libcurl does not start: ") + curl_easy_strerror(result));
  }
}

/// Throws if an option was not set. Only a mistake of the SDK or a libcurl without a feature fails.
void require_set(CURLoption option, CURLcode result) {
  if (result == CURLE_OUT_OF_MEMORY) throw std::bad_alloc();
  if (result != CURLE_OK) {
    throw std::logic_error("libcurl refuses its option " + std::to_string(option) + ": " +
                           curl_easy_strerror(result));
  }
}

/// Sets one option of a handle.
template <class Value>
void set(CURL* easy, CURLoption option, Value value) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): libcurl has no other function for it.
  require_set(option, curl_easy_setopt(easy, option, value));
}

/// Takes away the folder with certificates that libcurl has as its default on many systems.
void trust_no_folder(CURL* easy, CURLoption option) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): libcurl has no other function for it.
  const CURLcode result = curl_easy_setopt(easy, option, static_cast<const char*>(nullptr));
  // A TLS library that reads no folder has none as its default.
  if (result != CURLE_NOT_BUILT_IN) require_set(option, result);
}

template <class Value>
Value info(CURL* easy, CURLINFO name) {
  Value value{};
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): libcurl has no other function for it.
  curl_easy_getinfo(easy, name, &value);
  return value;
}

/// Ends the attempt if a function of a multi handle fails, which needs a lack of memory.
void check(CURLMcode result, Cause cause) {
  if (result != CURLM_OK) throw NoReply(cause, curl_multi_strerror(result));
}

/// The header lines of one request.
class HeaderLines {
 public:
  void add(const std::string& line) {
    constexpr std::string_view breaks("\r\n\0", 3);
    if (line.find_first_of(breaks) != std::string::npos) {
      throw std::invalid_argument("the header " + line.substr(0, line.find(':')) +
                                  " has a line break or a NUL byte");
    }
    curl_slist* const longer = curl_slist_append(lines_.get(), line.c_str());
    if (longer == nullptr) throw std::bad_alloc();
    // The first line stays the first, and it owns the others.
    if (lines_ == nullptr) lines_.reset(longer);
  }
  [[nodiscard]] curl_slist* get() const { return lines_.get(); }

 private:
  struct Free {
    void operator()(curl_slist* lines) const { curl_slist_free_all(lines); }
  };
  std::unique_ptr<curl_slist, Free> lines_{};
};

/// Returns a header of the last reply, and not of a 103 reply or of a proxy.
std::optional<std::string> header_of(CURL* easy, const char* name) {
  curl_header* found = nullptr;
  if (curl_easy_header(easy, name, 0, CURLH_HEADER, -1, &found) != CURLHE_OK) return std::nullopt;
  return std::string(found->value);
}

/// Before libcurl uses a kept connection again, it looks if the server has ended it. But 8.22 and
/// 8.23 look only if their last look or request is a second ago.
bool looks_too_late() {
  const unsigned int version = curl_version_info(CURLVERSION_NOW)->version_num;
  return version >= 0x081600 && version < 0x081800;
}

bool is_tls_failure(CURLcode result) {
  return result == CURLE_SSL_CONNECT_ERROR || result == CURLE_PEER_FAILED_VERIFICATION ||
         result == CURLE_SSL_CACERT_BADFILE;
}

std::string reason_of(CURLcode result) {
  std::string reason = curl_easy_strerror(result);
  if (is_tls_failure(result)) {
    reason += "; ClientOptions::ca_file names the certificates to trust";
  }
  return reason;
}

}  // namespace

class CurlTransport::Slot {
 public:
  Slot() {
    if (multi_ == nullptr || easy_ == nullptr) throw std::bad_alloc();
#if LIBCURL_VERSION_NUM < 0x081400
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): only a later header has it.
    constexpr auto quick_exit = static_cast<CURLMoption>(21);
#else
    constexpr auto quick_exit = CURLMOPT_QUICK_EXIT;
#endif
    // From 8.20, the end of a name lookup belongs to the multi handle.
    if (curl_version_info(CURLVERSION_NOW)->version_num >= 0x081400) {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): libcurl has no other function for it.
      check(curl_multi_setopt(multi_.get(), quick_exit, 1L), Cause::not_sent);
    }
  }

  /// Sends one request. `is_good` becomes true if the connection can be used again.
  HttpReply send(const TransportSettings& settings, const HttpRequest& request,
                 const Deadline& deadline, const Lifetime& lifetime, bool& is_good) {
    // It keeps the connection, and nothing of the request before.
    curl_easy_reset(easy_.get());
    attempt_ = Attempt();
    const HeaderLines lines = header_lines(request);
    set(easy_.get(), CURLOPT_HTTPHEADER, lines.get());
    set_request(request);
    set_limits(deadline);
    set_connection(settings, request.url);
    set_callbacks();
    const CURLcode result = run(deadline, lifetime);
    if (attempt_.failure) std::rethrow_exception(attempt_.failure);
    is_good = result == CURLE_OK;
    return reply_of(result, deadline);
  }

  void wake() const noexcept { curl_multi_wakeup(multi_.get()); }

  /// Starts the time in which no call uses the slot.
  void rest() noexcept { idle_since_ = Clock::now(); }
  [[nodiscard]] bool is_too_old() const noexcept {
    return Clock::now() - idle_since_ > longest_idle_time;
  }
  /// Returns whether the server has ended the connection while no call used the slot, if libcurl
  /// does not look itself.
  [[nodiscard]] bool has_ended() const noexcept {
    if (!looks_too_late_) return false;
    // Only the end of the connection can be read now, because each request got its whole reply.
    curl_waitfd connection{connection_, CURL_WAIT_POLLIN, 0};
    curl_multi_poll(multi_.get(), &connection, 1, 0, nullptr);
    return connection.revents != 0;
  }

 private:
  struct EndMulti {
    void operator()(CURLM* multi) const { curl_multi_cleanup(multi); }
  };
  struct EndEasy {
    void operator()(CURL* easy) const { curl_easy_cleanup(easy); }
  };

  /// What the callbacks find out in one attempt.
  struct Attempt {
    std::string body{};
    bool is_sent = false;
    bool was_sent_twice = false;
    bool is_too_large = false;
    /// The rest of the body of an error is not read.
    bool is_cut = false;
    std::exception_ptr failure{};
  };

  static HeaderLines header_lines(const HttpRequest& request) {
    HeaderLines lines;
    // libcurl leaves out a header without a value, except in this form.
    for (const auto& [name, value] : request.headers) {
      std::string line = name;
      line += value.empty() ? ";" : ": ";
      lines.add(line += value);
    }
    lines.add("Expect:");
    if (!request.body) lines.add("Content-Type:");
    return lines;
  }

  void set_request(const HttpRequest& request) const {
    CURL* const easy = easy_.get();
    set(easy, CURLOPT_URL, request.url.c_str());
    set(easy, CURLOPT_CUSTOMREQUEST, request.method.c_str());
    if (request.body) {
      set(easy, CURLOPT_POSTFIELDS, request.body->data());
      set(easy, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(request.body->size()));
    } else if (request.method != "GET" && request.method != "DELETE") {
      set(easy, CURLOPT_POSTFIELDS, "");
      set(easy, CURLOPT_POSTFIELDSIZE_LARGE, curl_off_t{0});
    }
    set(easy, CURLOPT_PATH_AS_IS, 1L);
    set(easy, CURLOPT_FOLLOWLOCATION, 0L);
    set(easy, CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_1_1));
  }

  void set_limits(const Deadline& deadline) const {
    // `long` has 32 bits on Windows. The loop ends a call with a longer limit.
    constexpr std::int64_t most = std::numeric_limits<std::int32_t>::max();
    const auto left = static_cast<long>(std::min<std::int64_t>(deadline.left().count(), most));
    // 0 would mean no limit.
    if (left == 0) throw NoReply(Cause::timeout, "no time is left");
    set(easy_.get(), CURLOPT_TIMEOUT_MS, left);
    set(easy_.get(), CURLOPT_CONNECTTIMEOUT_MS, left);
    // Without it, the end of a slow name lookup would be waited for.
    set(easy_.get(), CURLOPT_QUICK_EXIT, 1L);
    set(easy_.get(), CURLOPT_NOSIGNAL, 1L);
  }

  void set_connection(const TransportSettings& settings, const std::string& url) const {
    CURL* const easy = easy_.get();
    // A list of both fails in a libcurl without TLS.
    set(easy, CURLOPT_PROTOCOLS_STR, url.substr(0, url.find(':')).c_str());
    set(easy, CURLOPT_MAXAGE_CONN, static_cast<long>(longest_idle_time.count()));
    set(easy, CURLOPT_SSL_VERIFYPEER, 1L);
    set(easy, CURLOPT_SSL_VERIFYHOST, 2L);
    if (settings.ca_file) {
      set(easy, CURLOPT_CAINFO, settings.ca_file->c_str());
      set(easy, CURLOPT_PROXY_CAINFO, settings.ca_file->c_str());
      trust_no_folder(easy, CURLOPT_CAPATH);
      trust_no_folder(easy, CURLOPT_PROXY_CAPATH);
      // On Windows, libcurl asks if a certificate was revoked. An authority of a company often
      // publishes no list of those. A certificate that is on a list is still refused.
      constexpr auto best_effort = static_cast<long>(CURLSSLOPT_REVOKE_BEST_EFFORT);
      set(easy, CURLOPT_SSL_OPTIONS, best_effort);
      set(easy, CURLOPT_PROXY_SSL_OPTIONS, best_effort);
    }
    // A proxy never gets the API key in its CONNECT, and its headers are none of the reply.
    set(easy, CURLOPT_HEADEROPT, static_cast<long>(CURLHEADER_SEPARATE));
    set(easy, CURLOPT_SUPPRESS_CONNECT_HEADERS, 1L);
    switch (settings.proxy_from) {
      case ProxyFrom::nowhere:
        set(easy, CURLOPT_PROXY, "");
        break;
      case ProxyFrom::code:
        set(easy, CURLOPT_PROXY, settings.proxy.c_str());
        // Else the no_proxy of the environment would win.
        set(easy, CURLOPT_NOPROXY, "");
        break;
      case ProxyFrom::environment:
        break;
    }
  }

  void set_callbacks() {
    set(easy_.get(), CURLOPT_PREREQFUNCTION, on_request);
    set(easy_.get(), CURLOPT_PREREQDATA, static_cast<void*>(&attempt_));
    set(easy_.get(), CURLOPT_WRITEFUNCTION, on_body);
    set(easy_.get(), CURLOPT_WRITEDATA, static_cast<void*>(this));
  }

  /// Without this, libcurl sends a request again if a connection that it kept dies.
  static int on_request(void* user, char* /*ip*/, char* /*local_ip*/, int /*port*/,
                        int /*local_port*/) {
    Attempt& attempt = *static_cast<Attempt*>(user);
    attempt.was_sent_twice = attempt.is_sent;
    attempt.is_sent = true;
    return attempt.was_sent_twice ? CURL_PREREQFUNC_ABORT : CURL_PREREQFUNC_OK;
  }

  /// No exception may go through libcurl.
  static std::size_t on_body(char* data, std::size_t /*one*/, std::size_t size, void* user) {
    Slot& slot = *static_cast<Slot*>(user);
    try {
      return slot.add_to_body({data, size}) ? size : CURL_WRITEFUNC_ERROR;
    } catch (...) {
      slot.attempt_.failure = std::current_exception();
      return CURL_WRITEFUNC_ERROR;
    }
  }

  /// Returns false to end the transfer.
  bool add_to_body(std::string_view data) {
    const bool succeeded = is_success(info<long>(easy_.get(), CURLINFO_RESPONSE_CODE));
    const std::size_t most = succeeded ? most_bytes : most_bytes_of_an_error;
    const std::size_t room = most - attempt_.body.size();
    if (data.size() <= room) {
      attempt_.body.append(data);
      return true;
    }
    attempt_.is_too_large = succeeded;
    attempt_.is_cut = !succeeded;
    attempt_.body.append(data.substr(0, room));
    return false;
  }

  CURLcode run(const Deadline& deadline, const Lifetime& lifetime) {
    CURLM* const multi = multi_.get();
    check(curl_multi_add_handle(multi, easy_.get()), Cause::not_sent);
    const auto remove = [multi](CURL* easy) { curl_multi_remove_handle(multi, easy); };
    const std::unique_ptr<CURL, decltype(remove)> added(easy_.get(), remove);
    while (true) {
      if (lifetime.closed()) throw NoReply(Cause::closed, "the client was closed");
      int running = 0;
      const CURLMcode performed = curl_multi_perform(multi, &running);
      check(performed, cause_of(false, attempt_.is_sent, deadline.left()));
      int waiting = 0;
      while (const CURLMsg* const message = curl_multi_info_read(multi, &waiting)) {
        if (message->msg != CURLMSG_DONE) continue;
        // Later, libcurl does not tell it any more.
        connection_ = info<curl_socket_t>(easy_.get(), CURLINFO_ACTIVESOCKET);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-union-access): `msg` says which one is there.
        return message->data.result;
      }
      if (deadline.passed()) throw NoReply(Cause::timeout, "the time limit ended");
      constexpr std::chrono::milliseconds longest(1000);
      const auto wait = static_cast<int>(std::min(deadline.left(), longest).count());
      check(curl_multi_poll(multi, nullptr, 0, wait, nullptr),
            cause_of(false, attempt_.is_sent, deadline.left()));
    }
  }

  HttpReply reply_of(CURLcode result, const Deadline& deadline) {
    CURL* const easy = easy_.get();
    const auto status = static_cast<int>(info<long>(easy, CURLINFO_RESPONSE_CODE));
    const long connect_status = info<long>(easy, CURLINFO_HTTP_CONNECTCODE);
    if (status == 407 || connect_status == 407) {
      throw NoReply(Cause::proxy_password, "the proxy wants a user name and a password");
    }
    if (attempt_.is_too_large) {
      throw NoReply(Cause::too_large, "the body is larger than 64 MiB", status);
    }
    if (attempt_.was_sent_twice) throw NoReply(Cause::lost, "the connection broke");
    if (result != CURLE_OK && !attempt_.is_cut) {
      // The code of libcurl does not tell if the request left: for a second try it opens a new
      // connection, and the code is the one of that.
      const Cause cause =
          cause_of(result == CURLE_OPERATION_TIMEDOUT, attempt_.is_sent, deadline.left());
      if (connect_status != 0 && !is_success(connect_status)) {
        throw NoReply(cause, "the proxy refused with status " + std::to_string(connect_status));
      }
      throw NoReply(cause, reason_of(result));
    }
    return {status, std::move(attempt_.body), header_of(easy, "X-Request-ID"),
            header_of(easy, "Retry-After")};
  }

  std::unique_ptr<CURLM, EndMulti> multi_{curl_multi_init()};
  std::unique_ptr<CURL, EndEasy> easy_{curl_easy_init()};
  Attempt attempt_{};
  curl_socket_t connection_ = CURL_SOCKET_BAD;
  bool looks_too_late_ = looks_too_late();
  Clock::time_point idle_since_{};
};

CurlTransport::CurlTransport(TransportSettings settings) : settings_(std::move(settings)) {
  start_curl();
}

CurlTransport::~CurlTransport() = default;

HttpReply CurlTransport::send(const HttpRequest& request, const Deadline& deadline,
                              const Lifetime& lifetime) {
  const auto slot = take();
  bool is_good = false;
  try {
    HttpReply reply = slot->send(settings_, request, deadline, lifetime, is_good);
    give_back(slot, is_good, lifetime);
    return reply;
  } catch (...) {
    give_back(slot, false, lifetime);
    throw;
  }
}

CurlTransport::Slots::iterator CurlTransport::take() {
  Slots ended;
  {
    const std::scoped_lock hold(mutex_);
    move_old_slots_to(ended);
    while (!idle_.empty()) {
      const auto last = std::prev(idle_.end());
      const bool has_ended = last->has_ended();
      Slots& next = has_ended ? ended : busy_;
      next.splice(next.end(), idle_, last);
      if (!has_ended) return last;
    }
  }
  Slots fresh;
  fresh.emplace_back();
  const std::scoped_lock hold(mutex_);
  busy_.splice(busy_.end(), fresh);
  return std::prev(busy_.end());
}

void CurlTransport::give_back(Slots::iterator slot, bool is_good,
                              const Lifetime& lifetime) noexcept {
  Slots ended;
  const std::scoped_lock hold(mutex_);
  // close() closes the lifetime before it calls close_idle(), so none stays after both.
  if (is_good && idle_.size() < most_idle_slots && !lifetime.closed()) {
    slot->rest();
    idle_.splice(idle_.end(), busy_, slot);
  } else {
    ended.splice(ended.end(), busy_, slot);
  }
  move_old_slots_to(ended);
}

void CurlTransport::move_old_slots_to(Slots& ended) noexcept {
  while (!idle_.empty() && idle_.front().is_too_old()) {
    ended.splice(ended.end(), idle_, idle_.begin());
  }
}

void CurlTransport::wake() noexcept {
  // No busy slot can be destroyed as long as the mutex is held.
  const std::scoped_lock hold(mutex_);
  for (const Slot& slot : busy_) slot.wake();
}

void CurlTransport::close_idle() noexcept {
  Slots ended;
  const std::scoped_lock hold(mutex_);
  ended.swap(idle_);
}

Cause cause_of(bool timed_out, bool is_sent, std::chrono::milliseconds left) noexcept {
  // The clock of libcurl can be a little ahead. If more time is left, the system gave up.
  constexpr std::chrono::milliseconds most(50);
  if (timed_out && left <= most) return Cause::timeout;
  return is_sent ? Cause::lost : Cause::not_sent;
}

CurlFeatures curl_features() {
  start_curl();
  const curl_version_info_data& found = *curl_version_info(CURLVERSION_NOW);
  const auto has = [&](unsigned int feature) {
    return (static_cast<unsigned int>(found.features) & feature) != 0;
  };
  return {found.version, found.version_num, has(CURL_VERSION_ASYNCHDNS), has(CURL_VERSION_SSL),
          has(CURL_VERSION_HTTPS_PROXY)};
}

void require_curl(const CurlFeatures& found, const CurlNeeds& needs) {
  const auto refuse = [&](std::string_view need) {
    std::string message = "this process has libcurl ";
    message.append(found.version).append(", and the SDK needs ").append(need);
    throw std::logic_error(message);
  };
  if (found.number < oldest_version) refuse("version 7.87.0 or later");
  if (!found.looks_names_up_in_a_thread) refuse("one that looks names up in a thread");
  if (needs.tls && !found.has_tls) refuse("one with TLS for a URL that starts with https");
  if (needs.https_proxy && !found.has_https_proxy) {
    refuse("one that can use a proxy whose URL starts with https");
  }
}

}  // namespace permit::detail
