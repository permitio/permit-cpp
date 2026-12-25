# Decisions

How the C++ SDK reads the replies of the PDP. The tests in `tests/unit/checks` and
`tests/services/auth_zen_test.cpp` check the replies, the statuses and the requests on this page.

## Rules

- A call allows only if the reply has the JSON value `true` in the field that the table names.
- A call denies only if that field is `false`. Anything else throws, so an error never looks like a
  decision.
- The SDK has no fallback value. An application that prefers one catches `permit::Error`, and
  returns `false` or an empty list there.
- `result`, `debug` and `query` in a reply are never read. `result` can be `false` while `allow` is
  `true`.
- Names in a reply are matched exactly. A name that is there twice makes the reply invalid.

## Replies with status 200 to 299

| Call | Reply | Outcome |
| --- | --- | --- |
| `check`, `check_url` | `{"allow": true}`, with any other fields | `true` |
| | `{"allow": false}`, with any other fields | `false` |
| | `allow` is missing, null, a text, a number, an object or a list | throws |
| | `allow` is only inside `result` or another field, is spelled `Allow`, or is there twice | throws |
| `bulk_check`, `filter_objects` | `{"allow": [...]}` with one decision for each check | each decision, in the order of the checks |
| | More or fewer decisions than checks | throws |
| | One decision that `check` would not accept | throws, for the whole call |
| | `allow` is missing, or is not a list | throws |
| | No checks | an empty list, and no request |
| `check_in_all_tenants` | `{"allowed_tenants": [...]}`, each `{"allow": true, "tenant": {"key": ...}}` | the tenants, in the order of the reply |
| | An entry with `"allow": false` | the tenant is left out |
| | `{"allowed_tenants": []}` | an empty list |
| | An entry without a valid `allow` or `tenant`, also if it denies | throws, for the whole call |
| | `allowed_tenants` is missing, or is not a list | throws |
| `get_user_tenants` | `[{"key": ..., "attributes": {...}}]` | the tenants, in the order of the reply |
| | `[]` | an empty list |
| | A tenant without a key, or a reply that is not a list | throws |
| `get_user_permissions` | An object with `{"permissions": [...]}` for each tenant or resource | the permissions by object |
| | `{}` | an empty map |
| | An entry without a list of texts in `permissions` | throws, for the whole call |
| | The reply is not an object, or has an object twice | throws |
| `get_authorized_users` | `{"resource": ..., "tenant": ..., "users": {...}}`, with a list of assignments for each user | the users who have an assignment |
| | `"users": {}` | no users |
| | A field is missing, or an assignment has no user, tenant, resource or role | throws, for the whole call |
| `auth_zen().evaluation` | `{"decision": true}` or `{"decision": false}`, with any other fields | the decision |
| | `decision` is missing, or is not `true` or `false` | throws |
| `auth_zen().evaluations` | `{"evaluations": [...]}` with one decision for each question | each decision, in the order of the questions |
| | More or fewer decisions than questions, or one that `evaluation` would not accept | throws, for the whole call |
| | No questions | an empty list, and no request |
| `auth_zen().search_subjects`, `search_resources`, `search_actions` | `{"results": [...], "page": {...}}` | the results of every page |
| | A result without its type and ID, or an action without its name | throws, for the whole call |
| | `next_token` is one that an earlier page had | throws |
| Every call | An empty body, HTML, cut JSON, `null`, or text after the JSON | throws |

An invalid reply throws `UnexpectedResponseError`.

## Other statuses

| Status | Outcome | Sent again first |
| --- | --- | --- |
| 300 to 399 | `UnexpectedResponseError`. The SDK follows no redirect. | no |
| 401 | `UnauthorizedError` | no |
| 403 | `ForbiddenError`. The PDP has another API key than the client. | no |
| 404 with an empty body, 405 or 501, from `check_in_all_tenants`, `check_url` or `get_local_role_assignments` | The error of the status. Its message says that only the PDP container has the operation, and for `check_in_all_tenants` that `get_user_permissions` works on the cloud PDP. | no |
| Any other 404 | `NotFoundError` | no |
| 422 | `ValidationError` | no |
| 429 | `RateLimitError` | yes |
| 500, 502, 503, 504 | `ServerError` | yes |
| Any other status | `ApiError`, or `ServerError` from 500 | no |
| No reply | `ConnectionError` | yes |
| No complete reply in time | `TimeoutError` | no |

A decision changes nothing, so its POST is safe to send again. All attempts share the timeout of the
call. [The HTTP client](http-client.md) has the waits between them.

## Requests

- **Environment.** The PDP decides with the data of the environment that its own API key belongs to.
  `with_scope` does not change where a decision comes from.
- **Keys** are sent unchanged in the JSON body. A blank key, action, tenant or URL throws
  `std::invalid_argument` before anything is sent. An empty resource key would otherwise turn a
  check of one object into a check of its whole type.
- **A type and a key in one text.** `"document:readme"` for a `Resource` is the object `readme` of
  the type `document`: the first colon splits. `"document"` is the whole type, and `"document:"`
  throws. If a key comes from outside, pass it as the second argument: `Resource("document", key)`.
- **Text** that is not valid UTF-8 throws `std::invalid_argument`, in keys, attributes and contexts.
- **Numbers** are sent with all their digits. Send an ID of more than 18 digits as text. A number
  that JSON does not have, such as an infinite one, throws `std::invalid_argument`.
- **Tenant.** A resource without a tenant is checked in the default tenant of the client. The tenant
  is also sent as `tenant` in the context of the resource, unless that context has one of its own.
  `check_in_all_tenants` does not add it there: the PDP puts each tenant only in the tenant field of
  the resource, so the copy would name another one.
  The PDP counts the roles that the user has in the tenant of the request, and does not compare it
  with the tenant of the stored object. Take the tenant from your own data, not from the request of
  a user. `check_in_all_tenants` can return a tenant that the object is not in, for the same reason.
  If `ClientOptions::default_tenant` is `std::nullopt`, a resource without a tenant throws
  `std::invalid_argument` in `check`, `bulk_check`, `filter_objects` and `get_authorized_users`,
  before anything is sent. One such resource refuses a whole `bulk_check` or `filter_objects`. The
  client does not send the call without a tenant, because the cloud PDP decides such a check in the
  tenant `default`, so it could still allow a check whose tenant was forgotten. A `tenant` in a
  context does not count as the tenant of the resource. `check_in_all_tenants` needs no tenant, and
  then sends none.
  The AuthZEN calls do not add the default tenant. Name it with `AuthZenResource::tenant`, which is
  sent as the property `tenant` of the resource. For an evaluation without it, the PDP container
  ignores the roles that the subject has in a tenant, and can ignore those on the object too. The
  cloud PDP decides in the tenant `default`. A property called `tenant` in
  `AuthZenResource::properties` throws `std::invalid_argument`. The PDP would take it for the tenant,
  so whoever may change a stored attribute of that name could choose the tenant.
- **Attributes** that a call sends count for that call only. In the PDP container, they win over the
  stored attributes of the same name, and over those that your own policy code sets. Two objects
  under one name are merged at every depth: a name that the call leaves out keeps its stored value,
  and an empty object changes nothing. Any other value, also a list or a null, replaces the stored
  one as a whole.
  A resource from `search_resources` has the stored attributes of the time of the search, and an
  evaluation sends them. Clear its `properties` first, and the PDP container reads the current ones.
- **Context.** Every call sends the context of the client, merged with that of the call. In
  `bulk_check`, each check has its own. The call wins for a name that both have, and two objects
  under one name are merged in the same way.
- **Empty objects and values that are not set** are left out. The PDP refuses a null in their place.
- **Filters** of `get_user_permissions`: an empty list throws `std::invalid_argument`, so a lookup of
  yours that found nothing does not ask for everything. `std::nullopt` and `{}` do not filter.
- **`X-Tenant-ID`** is sent with `check` and `check_url`, so that a proxy can choose between PDPs
  that hold different tenants. The PDP does not read it. A key that a header cannot hold, such as
  one with a space or a letter outside ASCII, is left out of the header, and is still in the body.
- **A closed client** throws `std::logic_error`, also for an empty list.

## What the PDP leaves out

- A container that has not loaded its policy yet answers `check_url` with `false`, and
  `check_in_all_tenants` and `get_user_tenants` with an empty list, all with status 200. The SDK
  cannot tell that from a real answer. `check` throws then, because the container answers it with
  status 500.
- `check_url` checks the resource type of the URL rule. The parts of the URL are attributes, not the
  key of an object, so roles on one object do not count. The PDP also denies a URL that has two
  values for a query parameter that the rule reads.
- `get_user_tenants` has no tenant in which the user is a member without a role.
- `get_user_permissions` has the permissions from attribute-based rules only if the context has
  `enable_abac_user_permissions` set to `true`, and only for the resource types of the query. Name
  `__tenant` there too, to keep what the roles in tenants allow.
- `UserPermissionsQuery::tenants` narrows the result, and is not a permission check. Before you use
  an entry for one tenant, compare the key of its tenant with the key of that tenant.
- `get_authorized_users` and `search_subjects` have a user whom only an attribute-based rule allows
  only if the context has `enable_abac_authorized_users` set to `true`.
- In `get_user_permissions`, `get_authorized_users` and the AuthZEN searches of the PDP container,
  attribute-based rules are decided without the context of the call. If your own policy code makes
  an attribute from the context, a rule on that attribute can decide otherwise there than in
  `check`.
- `search_subjects` finds nobody for a resource without a tenant.
- `search_resources` does not look at the action. It finds the objects on which the subject has any
  role, so it is not a decision. It leaves out what a role in the tenant allows, as does
  `search_actions`. A result does not name the tenant of the object. Set `AuthZenResource::tenant`
  before an evaluation. The properties of a result are the stored attributes of the object. The
  client leaves out one that is called `tenant`, because an evaluation would take it for the tenant.
- `search_actions` for a whole type has each action that the subject may do on at least one object
  of the type. The PDP container can find nothing for a resource with a tenant.
- The cloud PDP does not evaluate attribute-based rules, and does not say so.
