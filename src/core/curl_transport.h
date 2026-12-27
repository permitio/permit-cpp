#ifndef PERMIT_CORE_CURL_TRANSPORT_H
#define PERMIT_CORE_CURL_TRANSPORT_H

#include <chrono>
#include <list>
#include <mutex>
#include <string>

#include "core/transport.h"

namespace permit::detail {

/// Sends requests with libcurl. It keeps idle connections for later calls.
class CurlTransport final : public Transport {
 public:
  explicit CurlTransport(TransportSettings settings);
  CurlTransport(const CurlTransport&) = delete;
  CurlTransport& operator=(const CurlTransport&) = delete;
  ~CurlTransport() override;

  [[nodiscard]] HttpReply send(const HttpRequest& request, const Deadline& deadline,
                               const Lifetime& lifetime) override;
  void wake() noexcept override;
  void close_idle() noexcept override;

 private:
  /// A connection with its handles. It belongs to one attempt at a time.
  class Slot;
  using Slots = std::list<Slot>;

  Slots::iterator take();
  /// Keeps the slot for later if its connection is good and the client is open, else ends it.
  void give_back(Slots::iterator slot, bool is_good, const Lifetime& lifetime) noexcept;
  void move_old_slots_to(Slots& ended) noexcept;

  TransportSettings settings_;
  /// Guards both lists. A slot is destroyed after it left them, and without the mutex.
  std::mutex mutex_{};
  // GCC needs the whole Slot for a `{}` here.
  /// The one that was used last is at the end.
  Slots idle_;
  Slots busy_;
};

/// Returns why a request got no reply. `timed_out` is what libcurl says, and `left` is the time
/// that the call still has.
NoReply::Cause cause_of(bool timed_out, bool is_sent, std::chrono::milliseconds left) noexcept;

/// What the libcurl of this process can do.
struct CurlFeatures {
  /// Such as `8.7.1`.
  std::string version{};
  /// The version as one number, such as 0x080701.
  unsigned int number = 0;
  /// Without it, a name lookup would last longer than the time limit.
  bool looks_names_up_in_a_thread = false;
  bool has_tls = false;
  bool has_https_proxy = false;
};
CurlFeatures curl_features();

/// What the settings of a client need from libcurl.
struct CurlNeeds {
  bool tls = false;
  bool https_proxy = false;
};
/// Throws std::logic_error if the SDK cannot use this libcurl. The text has the version that is
/// there and the one that is needed.
void require_curl(const CurlFeatures& found, const CurlNeeds& needs);

}  // namespace permit::detail

#endif  // PERMIT_CORE_CURL_TRANSPORT_H
