#ifndef PERMIT_SERVICES_ELEMENTS_CONFIGS_H
#define PERMIT_SERVICES_ELEMENTS_CONFIGS_H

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

/// The configurations of Permit Elements.
///
/// A method that acts on one configuration takes its key or ID. It throws std::invalid_argument,
/// and sends nothing, for a text that cannot be one, such as a blank text or one with a slash.
///
/// Early access: it can change in any version.
class ElementsConfigsService {
 public:
  /// Returns one page of the configurations. `options` says which page to read, and how many items
  /// it has.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Page<ElementsConfigRead> list(const ListOptions& options = {}) const;
  /// Returns all of them, from the page of the options on. Only a loop over them sends requests.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Paged<ElementsConfigRead> all(const ListOptions& options = {}) const;

  /// Returns a configuration. Throws NotFoundError if there is no such configuration. `config` is
  /// its key or ID.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] ElementsConfigRead get(std::string_view config) const;

  /// Creates a configuration, and returns it. The `roles_to_levels` that it returns leaves out the
  /// roles of the new configuration. get() returns them.
  ///
  /// `config` has the key, the name and the type of the new configuration, its settings, and the
  /// level of each role.
  ///
  /// Throws ConflictError if the key is taken.
  ///
  /// Early access: it can change in any version.
  ElementsConfigRead create(const ElementsConfigCreate& config) const;

  /// Changes a configuration, and returns it after the change. Fields that are not set stay as they
  /// are. A webhook in the update replaces both the URL and the bearer token of the old one, so a
  /// webhook without a token removes the token.
  ///
  /// `config` is the key or the ID of the configuration, and `changes` has the fields to change.
  ///
  /// A role that `roles_to_levels` leaves out keeps its level. To take the level of a role away,
  /// list the role under `HIDDEN`. The `roles_to_levels` that it returns leaves out the roles that
  /// had no level before. get() returns them.
  ///
  /// Throws NotFoundError if there is no such configuration.
  ///
  /// Early access: it can change in any version.
  ElementsConfigRead update(std::string_view config, const ElementsConfigUpdate& changes) const;

  /// Deletes a configuration. `config` is its key or ID.
  ///
  /// Throws NotFoundError if there is no such configuration, unless an earlier attempt of this call
  /// may have deleted it.
  ///
  /// Early access: it can change in any version.
  void remove(std::string_view config) const;

 private:
  friend class Client;
  explicit ElementsConfigsService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_ELEMENTS_CONFIGS_H
