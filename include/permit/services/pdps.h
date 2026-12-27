#ifndef PERMIT_SERVICES_PDPS_H
#define PERMIT_SERVICES_PDPS_H

#include <memory>
#include <string_view>
#include <utility>

#include <permit/models.h>
#include <permit/page.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The configurations of the PDPs of an environment. A refresh tells PDPs to read all their data
/// again now, for example after a change in an external data source. A refresh needs an API key
/// with write or admin access to the environment.
class PdpsService {
 public:
  /// Returns one page of the PDP configurations. They do not have the API keys of the PDPs.
  /// ApiKeysService::get_environment_key returns the key of an environment. `options` says which
  /// page to read, and how many items it has.
  [[nodiscard]] Page<PdpConfigRead> list(const ListOptions& options = {}) const;
  /// Returns all of them, from the page of the options on. Only a loop over them sends requests.
  [[nodiscard]] Paged<PdpConfigRead> all(const ListOptions& options = {}) const;

  /// Tells every PDP of the environment to read its data again, and returns the ID of the refresh
  /// and the PDP configurations it is for. This does not wait until the PDPs have done so.
  ///
  /// The request has the reason, which the logs show. The API refuses a shard ID here.
  ///
  /// Throws NotFoundError if the environment has no PDP configuration. Throws ValidationError if
  /// the request has a shard ID, or if the environment has too many PDP configurations to refresh
  /// at once.
  PdpDataRefreshResponse refresh(const PdpDataRefreshRequest& request) const;

  /// Tells the PDP of one configuration to read its data again, and returns the ID of the refresh
  /// and the PDP configuration it is for. This does not wait until the PDP has done so.
  ///
  /// `pdp_id` is the ID of the PDP configuration. The request has the reason, which the logs show,
  /// and the shard to refresh. Without a shard, all of them read their data again.
  ///
  /// Throws NotFoundError if there is no such PDP configuration. Throws std::invalid_argument, and
  /// sends nothing, for a text that cannot be an ID, such as a blank text or one with a slash.
  PdpDataRefreshResponse refresh_pdp(std::string_view pdp_id,
                                     const PdpDataRefreshRequest& request) const;

 private:
  friend class Client;
  explicit PdpsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_PDPS_H
