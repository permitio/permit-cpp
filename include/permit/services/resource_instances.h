#ifndef PERMIT_SERVICES_RESOURCE_INSTANCES_H
#define PERMIT_SERVICES_RESOURCE_INSTANCES_H

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <permit/client_options.h>
#include <permit/models.h>
#include <permit/page.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The page and the filters of the lists of ResourceInstancesService. A filter that is not set,
/// which is `std::nullopt`, does not filter. A blank one throws std::invalid_argument.
struct ResourceInstanceListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of instances on a page, at most 100. If it is not set, `list` and `list_detailed`
  /// read 30, and `all` and `all_detailed` read pages of 100.
  std::optional<int> per_page{};
  /// Lists only the instances in a tenant, by its key or ID.
  std::optional<std::string> tenant{};
  /// Lists only the instances of a resource, by its key or ID, such as `document`.
  std::optional<std::string> resource{};
  /// Lists only the instances that match one of these keys or IDs. A key is given without its
  /// resource, such as `doc-1`.
  ///
  /// `list` and `all` find each key that contains a value, in upper or lower case, and take up to
  /// 25 values. `list_detailed` and `all_detailed` find only equal keys, and take up to 100.
  ///
  /// An empty list throws std::invalid_argument. `std::nullopt` and `{}` do not filter.
  std::optional<std::vector<std::string>> search{};
};

/// The resource instances of an environment, which are the objects to protect, such as one document
/// in a tenant.
///
/// A method that acts on one instance takes it with its resource, such as `document:doc-1`, or
/// takes its ID. It throws std::invalid_argument, and sends nothing, for a text that cannot be one,
/// such as a blank text or one with a slash.
///
/// Attributes take numbers from -2^63 to 2^64-1. Send a larger number as text. An integer keeps
/// every digit, and a decimal is rounded to 64-bit floating point.
class ResourceInstancesService {
 public:
  /// Returns one page of the resource instances, without their relationships. The page has no total
  /// count. To count the instances, use list_detailed() with one item on the page.
  ///
  /// `options` has the page and the filters, such as ResourceInstanceListOptions::tenant.
  [[nodiscard]] Page<ResourceInstanceRead> list(
      const ResourceInstanceListOptions& options = {}) const;
  /// Returns all resource instances that match, without their relationships, from the page of the
  /// options on. Only a loop over them sends requests.
  [[nodiscard]] Paged<ResourceInstanceRead> all(
      const ResourceInstanceListOptions& options = {}) const;

  /// Returns one page of the resource instances, with their relationships. `options` has the page
  /// and the filters, as in list().
  [[nodiscard]] Page<ResourceInstanceDetailedRead> list_detailed(
      const ResourceInstanceListOptions& options = {}) const;
  /// Returns all resource instances that match, with their relationships, from the page of the
  /// options on. Only a loop over them sends requests.
  [[nodiscard]] Paged<ResourceInstanceDetailedRead> all_detailed(
      const ResourceInstanceListOptions& options = {}) const;

  /// Returns a resource instance.
  ///
  /// Throws std::invalid_argument for the key `detailed` without its resource, because the API
  /// reads this path as list_detailed(). Throws NotFoundError if there is no such instance.
  [[nodiscard]] ResourceInstanceRead get(std::string_view instance) const;

  /// Creates a resource instance, and returns it as the API stored it.
  ///
  /// Throws ConflictError if the resource already has an instance with this key. Throws
  /// NotFoundError if there is no such resource or tenant.
  ResourceInstanceRead create(const ResourceInstanceCreate& instance) const;

  /// Changes the attributes of a resource instance, and returns the instance after the change. New
  /// attributes replace all old ones, and `nullptr` clears them. Attributes that are not set stay
  /// as they are.
  ///
  /// Throws NotFoundError if there is no such instance.
  ResourceInstanceRead update(std::string_view instance,
                              const ResourceInstanceUpdate& changes) const;

  /// Deletes a resource instance, with its relationship tuples and the assignments of roles on it.
  ///
  /// Throws NotFoundError if there is no such instance, unless an earlier attempt of this call may
  /// have deleted it.
  void remove(std::string_view instance) const;

  /// Creates each resource instance that does not exist, and replaces the attributes of each one
  /// that does. It takes at least one instance, and each instance once. Each has the keys of its
  /// resource and its tenant, because the API does not take IDs here.
  ///
  /// The API limits how many instances one call takes, see
  /// https://docs.permit.io/how-to/bulk-operations#bulk-limits.
  ///
  /// An instance that exists loses its attributes if the new definition leaves them out, and stays
  /// in its tenant even if the new definition names another. If the call fails with an error of the
  /// API, it changes nothing.
  ///
  /// Throws NotFoundError if an instance names a resource or a tenant that does not exist.
  void bulk_replace(const std::vector<ResourceInstanceCreate>& instances) const;

  /// Deletes resource instances, as remove() does. It takes at least one, each with its resource,
  /// such as `document:doc-1`. The API does not take IDs here. Instances that do not exist are
  /// skipped.
  ///
  /// The API limits how many instances one call takes, see
  /// https://docs.permit.io/how-to/bulk-operations#bulk-limits.
  ///
  /// Throws NotFoundError if an instance names a resource that does not exist. The call then
  /// deletes nothing.
  void bulk_delete(const std::vector<std::string>& instances) const;

  /// Returns a copy of the service whose create() and update() wait until the PDP container has the
  /// change. The time limit of a call is longer by this wait. What `wait` does not say about the
  /// time after it comes from ClientOptions::wait_for_sync.
  ///
  /// Every other method of the copy throws std::logic_error. So does this call, if
  /// ClientOptions::facts_via_pdp is not set.
  [[nodiscard]] ResourceInstancesService wait_for_sync(const SyncWait& wait) const;

 private:
  friend class Client;
  explicit ResourceInstancesService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_RESOURCE_INSTANCES_H
