# Errors, time limits and repeats

Every call that fails throws an exception. A call that returns has done its work, and its result is
complete. In the samples, `client` is a `permit::Client`, and the code includes `<permit/permit.h>`.

## No decision means no access

`check` returns `false` only if the PDP denied the action. If the PDP can't be reached, or its reply
is not a decision, `check` throws. If you want a failed check to count as a denial, say it in your
code:

```cpp
bool may_read(const permit::Client& client, const std::string& user,
              const permit::Resource& resource) {
  try {
    return client.check(user, "read", resource);
  } catch (const permit::Error& error) {
    std::cerr << "No access, because the check failed: " << error.what() << '\n';
    return false;
  }
}
```

A server can also let the exception through, and answer with status 503. A denial is then a 403, and
you see the difference in your metrics. Never return `true` in a `catch`.

`bulk_check`, `filter_objects` and all other questions to the PDP follow the same rule. They never
return a part of the result, or an empty one in place of an error.

## The exceptions

All of them derive from `permit::Error`, which is a `std::runtime_error`:

| Class | Meaning |
| --- | --- |
| `Error` | Any failed call. `operation()` names it, such as `create_user`. |
| `ApiError` | A reply with an error status. It has `status()`, `code()`, `request_id()` and `details()`. The next seven derive from it. |
| `UnauthorizedError` | Status 401. The Permit API or the PDP does not accept the API key. |
| `ForbiddenError` | Status 403. The API key may not do this, or the PDP runs with another API key than the client. |
| `NotFoundError` | Status 404. There is no such object, or the cloud PDP does not have the call. |
| `ConflictError` | Status 409. The object exists already, or something else is in the way. |
| `ValidationError` | Status 422. `details().errors` has the fields that were not accepted. |
| `RateLimitError` | Status 429, after the repeats. `details().retry_after` has the time to wait, if the reply names it. |
| `ServerError` | A status from 500 to 599, after the repeats |
| `ConnectionError` | No complete reply. The server can still have done the work. |
| `TimeoutError` | A `ConnectionError`, because the time limit of the call was over |
| `UnexpectedResponseError` | A reply that the client can't use, such as a redirect or a decision that is missing. It has `status()` and `request_id()`. |

Catch the ones that your application can act on:

```cpp
std::optional<permit::UserRead> find_user(const permit::Client& client, const std::string& key) {
  try {
    return client.users().get(key);
  } catch (const permit::NotFoundError&) {
    return std::nullopt;
  }
}
```

### What an error of the API says

```cpp
permit::UserCreate alice("alice");
alice.email = "alice at example";
try {
  client.users().create(alice);
} catch (const permit::ValidationError& error) {
  for (const permit::FieldError& field : error.details().errors) {
    std::cout << field.location << ": " << field.message << '\n';
  }
} catch (const permit::ApiError& error) {
  std::cout << "status " << error.status() << ", code " << error.code().value_or("none")
            << ", request " << error.request_id().value_or("none") << '\n';
}
```

`what()` is for a person. It names the call and the reason, and often says what to look at. Its text
can change in any version, so your code should look at the class, the `status()` or the `code()`. No
text has the API key in it. Give the `request_id()` to the support of Permit.

`what()` can have the text of the API, which can name a user. If you log it, treat it like other
data of your users. After status 400 of `user_invites().approve` the text of the API is only in
`details().detail`, because it can have personal data.

### Mistakes in the call

These are classes of the standard library and no `permit::Error`, so a `catch` for failed calls does
not hide them. Nothing is sent:

| Exception | Examples |
| --- | --- |
| `std::invalid_argument` | A blank key or filter, a filter that is an empty list, a text that is not valid UTF-8, or a setting that is not valid |
| `std::logic_error` | A call on a closed client, or a wait for a change without the setting `facts_via_pdp` |

`std::invalid_argument` derives from `std::logic_error`, so catch it first if you handle both. A key
that comes from a request can be blank. Look at it before the call, or catch `std::exception` where
you answer the request.

Test a `const char*`, such as the result of `std::getenv`, before you pass it as a text. The
standard library makes a `std::string` or a `std::string_view` of it before the SDK sees it, and a
null pointer crashes the program there. Only these places throw a `std::invalid_argument` for one:
the key of a `User` or a `Resource`, the ID of an AuthZEN subject or resource, an attribute, and an
optional field of a request model.

## Time limits

A call takes at most 30 seconds. That covers all of its attempts and the waits between them. Set a
shorter limit for checks where a user waits for the answer:

```cpp
using namespace std::chrono_literals;

permit::ClientOptions options;
options.timeout = 10s;     // For the Permit API and the PDP.
options.pdp_timeout = 2s;  // Another one for checks. There is an api_timeout too.
const permit::Client client(options);

// The same connections, with another limit for this check.
const bool allowed = client.with_timeout(500ms).check("alice", "read", "document");
std::cout << (allowed ? "Allowed" : "Denied") << '\n';
```

If the time is over, the call throws a `permit::TimeoutError`. A write that ran out of time can
still have changed something. A loop over [all pages of a list](lists.md#all-pages) makes one call
for each page, and each of them has the whole limit.

### Cancel a call

`with_timeout` and `with_scope` return a view: a client on the same connections. `close` on a view
ends only the calls of that view. So make the call with a view, and close it from another thread:

```cpp
const permit::Client view = client.with_timeout(std::chrono::seconds(30));
std::future<bool> check = std::async(std::launch::async, [view] {
  return view.check("alice", "read", "document");
});

view.close();
try {
  std::cout << (check.get() ? "Allowed" : "Denied") << '\n';
} catch (const std::exception&) {
  std::cout << "No decision\n";
}
```

A running call then throws a `permit::ConnectionError`, and a call that starts later a
`std::logic_error`.

## Repeats

Before it throws, the client sends a request again up to 3 times. What it repeats depends on what a
second request could do:

| Calls | Sent again after |
| --- | --- |
| Checks, reads, `remove` and every other removal, `replace` and `bulk_replace`, assigning a role, creating relationship tuples, `groups().assign_user_to_group`, `resource_roles().update_role_derivation_conditions`, `pdps().refresh` and `pdps().refresh_pdp` | Status 429, 500, 502, 503 and 504, and a connection that failed. Status 409 too, if an earlier attempt may have done the work |
| `users().sync` | The same, and each status 409 |
| Any other `create`, `update`, and the other calls that change something | Status 429 only, because the server did not do the work |
| `api_keys().rotate_secret` | Nothing |

- **The wait** is random. It is at most 0.2 seconds before the first repeat, and doubles for each
  further one, up to `max_backoff`. If the reply has `Retry-After`, the client waits that long.
- **No time left.** If the wait is longer than the time that the call has left, or than a minute,
  the call throws at once.
- **After a time limit** nothing is sent again.
- **Deletes.** If an attempt to delete one object by its key fails without a clear answer, and the
  next one finds no such object, the delete succeeds. The same is true for
  `tenants().remove_user`. Some removals that take a struct or a list throw a
  `permit::NotFoundError` then, although the first attempt can have done the work. Examples are
  `users().unassign_role`, `condition_set_rules().remove` and `tenants().bulk_delete`. The others
  skip what is not there. [The HTTP client](http-client.md#what-is-sent-again) names each one that
  throws.

A `create` that throws a `permit::ServerError` or a `permit::ConnectionError` can have done its
work. Read the object to find out.

Change the numbers in the settings. With `max_retries = 0`, each request is sent once:

```cpp
permit::ClientOptions options;
options.retry.max_retries = 1;
options.retry.max_backoff = std::chrono::seconds(1);
const permit::Client client(options);
```

[What is sent again](http-client.md#what-is-sent-again) has the complete rules.
