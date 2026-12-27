#ifndef PERMIT_SERVICES_API_KEYS_H
#define PERMIT_SERVICES_API_KEYS_H

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <permit/models.h>
#include <permit/page.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The page and the filters of ApiKeysService::list and ApiKeysService::all. A filter that is not
/// set, which is `std::nullopt`, does not filter. A blank one throws std::invalid_argument.
struct ApiKeyListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of keys on a page, at most 100. If it is not set, `list` reads 30, and `all` reads
  /// pages of 100.
  std::optional<int> per_page{};
  /// Lists only the keys of one level, such as ApiKeyObjectType::env for keys that act on one
  /// environment.
  std::optional<ApiKeyObjectType> object_type{};
  /// Lists only the keys that act on one project or on an environment of it. It takes the ID of the
  /// project. The API does not find a project by its key here.
  std::optional<std::string> project_id{};
};

/// The API keys of the organization. The scope of the client does not apply here.
///
/// To read, create, delete or rotate a key, the client needs an API key with admin access to the
/// organization, project or environment that the key is for. ApiKeysService::list and
/// ApiKeysService::get_environment_key say what they need.
///
/// The secret of a key is a Secret, which does not print. Secret::reveal returns its text.
///
/// The methods take the ID of a key. They throw std::invalid_argument, and send nothing, for a text
/// that cannot be one, such as a blank text or one with a slash.
class ApiKeysService {
 public:
  /// Returns one page of the API keys, without their secrets. get() returns the secret of a key.
  /// This needs an API key of the organization with admin access. `options` has the page and the
  /// filters, such as ApiKeyListOptions::object_type.
  [[nodiscard]] Page<ApiKeyRead> list(const ApiKeyListOptions& options = {}) const;
  /// Returns all API keys that match, without their secrets, from the page of the options on. Only
  /// a loop over them sends requests.
  [[nodiscard]] Paged<ApiKeyRead> all(const ApiKeyListOptions& options = {}) const;

  /// Returns an API key with its secret.
  ///
  /// Throws std::invalid_argument for the ID `scope`, because the API reads this path as
  /// Client::get_scope. Throws NotFoundError if there is no such key.
  [[nodiscard]] ApiKeyRead get(std::string_view api_key_id) const;

  /// Returns the API key of an environment with its secret. A PDP of the environment uses this key.
  /// It takes the key or the ID of the project, and of the environment. The client needs an API key
  /// with write or admin access to the environment.
  ///
  /// Throws NotFoundError if there is no such project or environment.
  [[nodiscard]] ApiKeyRead get_environment_key(std::string_view project,
                                               std::string_view environment) const;

  /// Creates an API key, and returns it with its secret.
  ApiKeyRead create(const ApiKeyCreate& api_key) const;

  /// Deletes an API key. Every client and PDP that uses the key loses access. `api_key_id` is its
  /// ApiKeyRead::id, and not the secret.
  ///
  /// Throws ForbiddenError if the API does not allow deleting the key, such as the one of an
  /// environment that get_environment_key() returns. Throws NotFoundError if there is no such key,
  /// unless an earlier attempt of this call may have deleted it.
  void remove(std::string_view api_key_id) const;

  /// Gives an API key a new secret, revokes the old one, and returns the key with the new secret. A
  /// client that uses the key needs to be built again with the new secret.
  ///
  /// `api_key_id` is the ApiKeyRead::id of the key, and not the secret.
  ///
  /// The request is sent once, whatever ClientOptions::retry says, because each rotation revokes
  /// the secret of the one before. After a ConnectionError or a ServerError the key can have a new
  /// secret, which get() returns. If this client uses the key itself, its old secret may no longer
  /// work, so read the new one with another API key.
  ///
  /// Throws NotFoundError if there is no such key.
  ApiKeyRead rotate_secret(std::string_view api_key_id) const;

 private:
  friend class Client;
  explicit ApiKeysService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_API_KEYS_H
