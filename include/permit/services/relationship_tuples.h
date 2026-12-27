#ifndef PERMIT_SERVICES_RELATIONSHIP_TUPLES_H
#define PERMIT_SERVICES_RELATIONSHIP_TUPLES_H

#include <memory>
#include <optional>
#include <string>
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

/// The page and the filters of the lists of RelationshipTuplesService. A filter that is not set,
/// which is `std::nullopt`, does not filter. A blank one throws std::invalid_argument.
struct RelationshipTupleListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of tuples on a page, at most 100. If it is not set, `list` and `list_detailed` read
  /// 30, and `all` and `all_detailed` read pages of 100.
  std::optional<int> per_page{};
  /// Lists only the tuples with an object. It is a resource instance, such as `document:doc-1`, or
  /// its ID.
  std::optional<std::string> object_key{};
  /// Lists only the tuples whose object is an instance of a resource, by the key or the ID of the
  /// resource, such as `document`.
  std::optional<std::string> object_type{};
  /// Lists only the tuples with a relation, by its key or ID, such as `parent`.
  std::optional<std::string> relation{};
  /// Lists only the tuples with a subject. It is a resource instance, such as `folder:f1`, or its
  /// ID.
  std::optional<std::string> subject{};
  /// Lists only the tuples whose subject is an instance of a resource, by the key or the ID of the
  /// resource, such as `folder`.
  std::optional<std::string> subject_type{};
  /// Lists only the tuples in a tenant, by its key or ID.
  std::optional<std::string> tenant{};
};

/// The relationship tuples of an environment. A tuple connects two resource instances with a
/// relation: the subject `folder:f1` is the `parent` of the object `document:doc-1`. For the
/// relations themselves, see ResourceRelationsService::create.
class RelationshipTuplesService {
 public:
  /// Returns one page of the relationship tuples. The page has no total count. To count the tuples,
  /// use list_detailed() with one item on the page.
  ///
  /// `options` has the page and the filters, such as RelationshipTupleListOptions::subject.
  [[nodiscard]] Page<RelationshipTupleRead> list(
      const RelationshipTupleListOptions& options = {}) const;
  /// Returns all relationship tuples that match, from the page of the options on. Only a loop over
  /// them sends requests.
  [[nodiscard]] Paged<RelationshipTupleRead> all(
      const RelationshipTupleListOptions& options = {}) const;

  /// Returns one page of the relationship tuples, with the details of the subject, the relation,
  /// the object and the tenant of each. `options` has the page and the filters, as in list().
  [[nodiscard]] Page<RelationshipTupleDetailedRead> list_detailed(
      const RelationshipTupleListOptions& options = {}) const;
  /// Returns all relationship tuples that match, with the details of the subject, the relation, the
  /// object and the tenant of each, from the page of the options on. Only a loop over them sends
  /// requests.
  [[nodiscard]] Paged<RelationshipTupleDetailedRead> all_detailed(
      const RelationshipTupleListOptions& options = {}) const;

  /// Creates a relationship tuple, and returns the tuple as the API stored it, or the one that
  /// exists already.
  ///
  /// A resource instance that does not exist is created too. If neither exists, the tuple needs a
  /// tenant. If one of the two exists, the other is created in the tenant of that one, so give that
  /// tenant or none. The returned tuple names the tenant.
  ///
  /// Throws NotFoundError if the two resources do not have such a relation. Throws ApiError if the
  /// two instances are in different tenants.
  RelationshipTupleRead create(const RelationshipTupleCreate& tuple) const;

  /// Deletes a relationship tuple. If both instances exist but the tuple does not, this does
  /// nothing.
  ///
  /// Throws NotFoundError if there is no such subject, relation or object.
  void remove(const RelationshipTupleDelete& tuple) const;

  /// Creates relationship tuples, at least one and at most 1000, as create() does. Those that exist
  /// already stay as they are. If the call fails with an error of the API, it creates nothing.
  ///
  /// If neither instance of a tuple exists, the tuple needs the key of a tenant, because the API
  /// does not take an ID here.
  ///
  /// Throws NotFoundError if a tuple names a relation that does not exist.
  void bulk_create(const std::vector<RelationshipTupleCreate>& tuples) const;

  /// Deletes relationship tuples, at least one and at most 1000. Tuples that do not exist between
  /// two instances that do are skipped.
  ///
  /// Throws NotFoundError if a tuple names a subject, a relation or an object that does not exist.
  /// The call then deletes nothing.
  void bulk_delete(const std::vector<RelationshipTupleDelete>& tuples) const;

  /// Returns a copy of the service whose create() waits until the PDP container has the tuple. The
  /// time limit of a call is longer by this wait. What `wait` does not say about the time after it
  /// comes from ClientOptions::wait_for_sync.
  ///
  /// Every other method of the copy throws std::logic_error. So does this call, if
  /// ClientOptions::facts_via_pdp is not set.
  [[nodiscard]] RelationshipTuplesService wait_for_sync(const SyncWait& wait) const;

 private:
  friend class Client;
  explicit RelationshipTuplesService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_RELATIONSHIP_TUPLES_H
