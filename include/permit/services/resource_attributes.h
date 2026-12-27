#ifndef PERMIT_SERVICES_RESOURCE_ATTRIBUTES_H
#define PERMIT_SERVICES_RESOURCE_ATTRIBUTES_H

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

/// The attributes that instances of a resource can have, with the type of each one. Conditions of a
/// resource set can use them.
///
/// A method takes the key or the ID of the resource, and of the attribute that it acts on. It
/// throws std::invalid_argument, and sends nothing, for a text that cannot be one, such as a blank
/// text or one with a slash.
class ResourceAttributesService {
 public:
  /// Returns one page of the attributes of a resource, without a total count. The page is empty if
  /// there is no such resource. `options` says which page to read, and how many items it has.
  [[nodiscard]] Page<ResourceAttributeRead> list(std::string_view resource,
                                                 const ListOptions& options = {}) const;
  /// Returns all of them, from the page of the options on. Only a loop over them sends requests.
  /// `resource` is the key or the ID of the resource, as in list().
  [[nodiscard]] Paged<ResourceAttributeRead> all(std::string_view resource,
                                                 const ListOptions& options = {}) const;

  /// Returns an attribute. Throws NotFoundError if there is no such resource or attribute.
  [[nodiscard]] ResourceAttributeRead get(std::string_view resource,
                                          std::string_view attribute) const;

  /// Creates an attribute, and returns it as the API stored it.
  ///
  /// Throws ConflictError if the resource already has an attribute with this key. Throws
  /// NotFoundError if there is no such resource.
  ResourceAttributeRead create(std::string_view resource,
                               const ResourceAttributeCreate& attribute) const;

  /// Changes an attribute, and returns it after the change. Fields that are not set stay as they
  /// are, and `nullptr` clears the description.
  ///
  /// Throws NotFoundError if there is no such resource or attribute.
  ResourceAttributeRead update(std::string_view resource, std::string_view attribute,
                               const ResourceAttributeUpdate& changes) const;

  /// Deletes an attribute.
  ///
  /// The API also deletes the resource sets of this resource whose conditions use it, with the sets
  /// below them and the rules of all these sets, so users can lose access. It keeps a set that uses
  /// the attribute only inside a `not`, and the sets of other resources.
  ///
  /// Throws NotFoundError if there is no such resource or attribute, unless an earlier attempt of
  /// this call may have deleted it.
  void remove(std::string_view resource, std::string_view attribute) const;

 private:
  friend class Client;
  explicit ResourceAttributesService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_RESOURCE_ATTRIBUTES_H
