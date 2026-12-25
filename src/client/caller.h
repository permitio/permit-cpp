#ifndef PERMIT_CLIENT_CALLER_H
#define PERMIT_CLIENT_CALLER_H

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <permit/client_options.h>
#include <permit/errors.h>
#include <permit/json.h>
#include <permit/page.h>

#include "core/call.h"
#include "core/deadline.h"
#include "json/body.h"
#include "json/codec.h"

namespace permit::detail {

/// Reads the paging of any options struct of a list.
template <class Options>
ListOptions paging(const Options& options) {
  return {options.page, options.per_page};
}

/// The body of a successful reply.
struct Reply {
  int status = 0;
  std::string body{};
  std::optional<std::string> request_id{};
};

/// Sends calls. Every service holds one, and every method of a service is one call to it.
class Caller : public std::enable_shared_from_this<Caller> {
 public:
  virtual ~Caller() = default;

  static constexpr int max_per_page = 100;
  static constexpr int max_per_page_of_role_assignments = 1000;

  /// Throws std::logic_error if the client is closed. Each method here that starts a call does it
  /// first. A service needs it if it tests an argument before, or can return without a request.
  virtual void require_open() const = 0;
  /// The time limit of a new call.
  [[nodiscard]] virtual Deadline deadline(const Call& call) const = 0;
  /// Sends a call, with its retries, within `deadline`. Throws for each status outside 200 to 299.
  [[nodiscard]] virtual Reply send(const Call& call, const Deadline& deadline) const = 0;
  /// Sends a further request of a method that needs several, all within the first `deadline`. If
  /// the client was closed in between, it throws ConnectionError, as for a call in progress.
  [[nodiscard]] virtual Reply send_next(const Call& call, const Deadline& deadline) const = 0;
  /// Returns a caller whose facts wait for the PDP. It refuses the facts that cannot wait.
  [[nodiscard]] virtual std::shared_ptr<const Caller> with_wait(const SyncWait& wait) const = 0;

  /// Sends a call and ignores the body of the reply.
  void run(const Call& call) const { static_cast<void>(send(call, deadline(call))); }

  /// Sends a call and reads one model, a list or a map.
  template <class T>
  [[nodiscard]] T read(const Call& call) const {
    return decode<T>(call, send(call, deadline(call)));
  }

  /// Reads one page. It takes a page of the API or a plain list.
  template <class T>
  [[nodiscard]] Page<T> list(Call call, const ListOptions& options) const {
    require_open();
    add_paging(call, options);
    const Reply reply = send(call, deadline(call));
    return decode_with(call, reply, &read_page<T>);
  }

  /// Reads all pages while a loop runs.
  template <class T>
  [[nodiscard]] Paged<T> all(Call call, ListOptions options, int most = max_per_page) const {
    require_open();
    options.per_page = std::min(options.per_page.value_or(most), most);
    check_paging(call, options);
    return Paged<T>(
        [self = shared_from_this(), call = std::move(call), options](int page) {
          return self->template list<T>(call, ListOptions{page, options.per_page});
        },
        options.page);
  }

  /// Reads a reply that send() returned.
  template <class T>
  [[nodiscard]] T decode(const Call& call, const Reply& reply) const {
    return decode_with(call, reply,
                       [](const Json& json) { return Codec<T>::read(json, the_reply); });
  }

  /// Reads a reply that send() returned with `reader`, which takes the Json of its body. For a
  /// reply that has to fit the call, such as one with as many entries as the call: `reader` throws
  /// InvalidReply for one that does not.
  template <class Reader>
  [[nodiscard]] auto decode_with(const Call& call, const Reply& reply, Reader reader) const
      -> decltype(reader(Json())) {
    try {
      return reader(read_body(reply.body));
    } catch (const InvalidReply& error) {
      throw unexpected(call, reply, error.what());
    }
  }

 private:
  static constexpr Where the_reply{"the reply", ""};

  static void check_paging(const Call& call, const ListOptions& options);
  static void add_paging(Call& call, const ListOptions& options);

  template <class T>
  [[nodiscard]] static Page<T> read_page(const Json& json) {
    Page<T> page;
    if (json.type() == Json::Type::array) {
      page.items = Codec<std::vector<T>>::read(json, the_reply);
      return page;
    }
    const ObjectReader in(json, "Page");
    in.required("data", page.items);
    in.optional("total_count", page.total_count);
    in.optional("page_count", page.page_count);
    return page;
  }

  /// Returns the error for a reply that the SDK cannot use.
  [[nodiscard]] virtual UnexpectedResponseError unexpected(const Call& call, const Reply& reply,
                                                           std::string_view problem) const = 0;
};

}  // namespace permit::detail

#endif  // PERMIT_CLIENT_CALLER_H
