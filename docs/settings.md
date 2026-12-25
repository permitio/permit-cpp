# Settings

All settings are members of `permit::ClientOptions`. Set the ones that you need, and give them to
the client. In the samples, the code includes `<permit/permit.h>`.

```cpp
using namespace std::chrono_literals;

permit::ClientOptions options;
options.pdp_url = "http://localhost:7766";
options.timeout = 10s;
const permit::Client client(options);
```

| Member | Environment variable | Default | Meaning |
| --- | --- | --- | --- |
| `api_key` | `PERMIT_API_KEY` | None, required | The API key. It is a secret. |
| `pdp_url` | `PERMIT_PDP_URL` | `http://localhost:7766` | The PDP that answers the checks |
| `api_url` | `PERMIT_API_URL` | `https://api.permit.io` | The Permit API |
| `timeout` | | 30 seconds | The [time limit](errors.md#time-limits) of a whole call, with its repeats |
| `api_timeout` | | `timeout` | Another limit for calls to the Permit API, and for [facts through the PDP](facts-through-the-pdp.md) |
| `pdp_timeout` | | `timeout` | Another limit for checks |
| `retry` | | 3 repeats, at most 5 seconds between two | How often a failed request is [sent again](errors.md#repeats) |
| `scope` | | That of the API key | The [project and environment](#project-and-environment) for the Permit API |
| `default_tenant` | | `default` | The [tenant](#default-tenant) of a resource without one |
| `context` | | Empty | What each check sends to the policy. The context of the call wins. |
| `facts_via_pdp` | | `false` | Sends the calls for users, role assignments and other [facts through the PDP](facts-through-the-pdp.md) |
| `wait_for_sync` | | The PDP decides | How long the PDP waits for a change. It needs `facts_via_pdp`. |
| `ca_file` | | The certificates of the system | A PEM file with the [certificates](#proxies-and-certificates) to trust |
| `proxy` | | That of the environment | The URL of a [proxy](#proxies-and-certificates) |
| `logger` | | None | Gets [one line for each request](logging.md) |

A value in code wins over the environment variable. An empty variable counts as not set. The client
checks all settings when you create it, and throws a `std::invalid_argument` with the name of the
one that is wrong. It sends nothing then.

## One client for the application

Create the client in `main`, and give it to the parts that need it. It keeps the connections for the
next call, so a new client for each check is slow:

```cpp
class Reports {
 public:
  explicit Reports(permit::Client client) : client_(std::move(client)) {}

  bool may_open(const std::string& user, const std::string& report) const {
    return client_.check(user, "read", permit::Resource("document", report));
  }

 private:
  permit::Client client_;
};
```

- **Copies.** A copy is another name for the same client, so you can pass it by value. The
  connections close with the last one.
- **Threads.** Many threads can call the same client. Each call blocks its thread.
- **No changes.** A client can't change. `with_timeout` and `with_scope` return another one on the
  same connections.
- **Closing.** `close` ends the calls that are running, and closes the connections. A later call
  throws a `std::logic_error`. An application that ends does not have to call it.
- **After a `fork()`**, create a new client in the child.

The constructor sends nothing. To find a wrong API key when your application starts, ask which
project and environment it belongs to:

```cpp
const permit::Scope scope = client.get_scope();
std::cout << "project " << scope.project.value_or("none") << ", environment "
          << scope.environment.value_or("none") << '\n';
```

## Project and environment

An API key belongs to an environment, a project or the organization. With the key of an environment
you need no setting: the first call to the Permit API asks which one it is. That is one more request
for each client, and checks never need it.

With the key of a project or an organization, name both. The client then does not ask, and
`get_scope` returns what you set:

```cpp
permit::ClientOptions options;
options.scope = permit::Scope("my-project", "staging");
const permit::Client client(options);
std::cout << client.users().get("alice").key << '\n';
```

`client.with_scope(permit::Scope("my-project", "staging"))` returns a client for another scope.

**The scope is only for calls to the Permit API.** The PDP decides with the data of the environment
that its own API key belongs to.

## Default tenant

A check of a resource without a tenant is about the default tenant. A new environment has a tenant
with the key `default`, and so has the setting. If your application has several tenants, turn it
off:

```cpp
permit::ClientOptions options;
options.default_tenant = std::nullopt;
const permit::Client client(options);

try {
  const bool allowed = client.check("alice", "read", "document:report-7");
  std::cout << (allowed ? "Allowed" : "Denied") << '\n';
} catch (const std::invalid_argument&) {
  std::cout << "A tenant is missing\n";
}
```

A check without a tenant then throws and sends nothing, so you notice one that you forgot.

## Proxies and certificates

For an `https:` URL, the client uses the proxy in the environment variables `https_proxy` or
`all_proxy`, except for the hosts in `no_proxy`. It reaches an `http:` URL, and a PDP on this
machine, directly. If no reply comes, the error names the variable, so that you check that proxy
too. It never shows the value. To name a proxy in code:

```cpp
permit::ClientOptions options;
options.proxy = "http://reports:p%40ss@proxy.example.com:3128";
const permit::Client client(options);
```

The user name and the password are percent-encoded: this one is `p@ss`. Always write the port:
without one, libcurl uses 1080, or 443 for a proxy with an `https:` URL. The setting wins over the
environment, also over `no_proxy`.

The client always checks the certificate of an `https:` server, and no setting turns that off. If
the certificates of the system don't have your own authority, name a PEM file:

```cpp
permit::ClientOptions options;
options.pdp_url = "https://pdp.example.com";
options.ca_file = "certificates.pem";
const permit::Client client(options);
```

The file takes the place of the certificates of the system, for the Permit API too. So put the
public ones into it as well. With the libcurl of macOS, it adds to those of the system.

On Windows, libcurl also checks if a certificate was revoked. With `ca_file`, it accepts one whose
authority publishes no list of revoked certificates, or a list that cannot be reached.

The client follows no redirect, so set the final address. Use `https:` for a PDP on another machine,
because each request holds the API key. [The HTTP client](http-client.md) has more about
connections, proxies and limits.
