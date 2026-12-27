#ifndef PERMIT_SERVICES_RESOURCE_RELATIONS_H
#define PERMIT_SERVICES_RESOURCE_RELATIONS_H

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

/// The relations of a resource to other resources, such as a folder that is the parent of a
/// document. A relation is defined on its object, which is the document in this example, and names
/// its subject.
///
/// The methods take the key or the ID of a resource and of a relation. They throw
/// std::invalid_argument, and send nothing, for a text that cannot be one, such as a blank text or
/// one with a slash.
class ResourceRelationsService {
 public:
  /// Returns one page of the relations of a resource. The page is empty if there is no such
  /// resource. `options` says which page to read, and how many items it has.
  [[nodiscard]] Page<RelationRead> list(std::string_view resource,
                                        const ListOptions& options = {}) const;
  /// Returns all of them, from the page of the options on. Only a loop over them sends requests.
  /// `resource` is the key or the ID of the resource, as in list().
  [[nodiscard]] Paged<RelationRead> all(std::string_view resource,
                                        const ListOptions& options = {}) const;

  /// Returns a relation. Throws NotFoundError if there is no such resource or relation.
  [[nodiscard]] RelationRead get(std::string_view resource, std::string_view relation) const;

  /// Creates a relation, and returns it as the API stored it. `resource` is the object of the
  /// relation, and RelationCreate::subject_resource its subject.
  ///
  /// Throws ConflictError if the resource already has a relation with this key. Throws
  /// NotFoundError if there is no such resource or subject resource.
  RelationRead create(std::string_view resource, const RelationCreate& relation) const;

  /// Deletes a relation, with the relationship tuples and the role derivations that use it. Users
  /// lose the access that they had through them.
  ///
  /// Throws NotFoundError if there is no such resource or relation, unless an earlier attempt of
  /// this call may have deleted it.
  void remove(std::string_view resource, std::string_view relation) const;

 private:
  friend class Client;
  explicit ResourceRelationsService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_RESOURCE_RELATIONS_H
