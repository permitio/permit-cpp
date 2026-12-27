#ifndef PERMIT_SERVICES_USER_ATTRIBUTES_H
#define PERMIT_SERVICES_USER_ATTRIBUTES_H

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

/// The attributes that users can have, with the type of each one. Conditions of a user set can use
/// them.
///
/// A method that acts on one attribute takes the key or the ID of the attribute. It throws
/// std::invalid_argument, and sends nothing, for a text that cannot be one, such as a blank text or
/// one with a slash.
class UserAttributesService {
 public:
  /// Returns one page of the user attributes, without a total count. `options` says which page to
  /// read, and how many items it has.
  [[nodiscard]] Page<ResourceAttributeRead> list(const ListOptions& options = {}) const;
  /// Returns all of them, from the page of the options on. Only a loop over them sends requests.
  [[nodiscard]] Paged<ResourceAttributeRead> all(const ListOptions& options = {}) const;

  /// Returns a user attribute. Throws NotFoundError if there is no such attribute.
  [[nodiscard]] ResourceAttributeRead get(std::string_view attribute) const;

  /// Creates a user attribute, and returns it as the API stored it. Throws ConflictError if users
  /// already have an attribute with this key.
  ResourceAttributeRead create(const ResourceAttributeCreate& attribute) const;

  /// Changes a user attribute, and returns it after the change. Fields that are not set stay as
  /// they are, and `nullptr` clears the description.
  ///
  /// Throws NotFoundError if there is no such attribute.
  ResourceAttributeRead update(std::string_view attribute,
                               const ResourceAttributeUpdate& changes) const;

  /// Deletes a user attribute.
  ///
  /// The API does not delete the user sets whose conditions use it, or their rules. Change those
  /// first, because a policy reads a deleted attribute as undefined.
  ///
  /// Throws NotFoundError if there is no such attribute, unless an earlier attempt of this call may
  /// have deleted it.
  void remove(std::string_view attribute) const;

 private:
  friend class Client;
  explicit UserAttributesService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_USER_ATTRIBUTES_H
