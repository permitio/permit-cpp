# The HTTP client

The SDK sends requests with libcurl. `src/core/curl_transport.cpp` is the only file that uses it,
and no public header has a type of it. libcurl 7.87.0 is the oldest version that works: in an older
one, a slow name lookup could last longer than the time limit of a call.

## What the SDK adds

- **One time limit for the whole call.** It covers the lookup of the scope, every attempt, the waits
  between them, and the body of the reply. A body that stalls ends at the time limit too.
- **No hidden second request.** If the server ends a connection that was kept, libcurl by itself
  sends the request again on a new one, also a `POST`. The SDK stops that, and decides by its own
  rules what is sent again.
- **HTTP/1.1 for every request.** Each call in progress has its own connection, so a call that times
  out ends only its own.
- **Separate connections for the Permit API and the PDP.** Up to 256 idle connections are kept for
  each of them. An idle one is used again for 30 seconds. The SDK has no thread in the background,
  so an older one is closed at the next call or by `close()`.
- **Limits for a body.** A successful reply above 64 MiB throws `UnexpectedResponseError`. The SDK
  reads a reply completely before it returns, so read long lists in pages. Of an error reply, it
  reads the first 1 MiB and keeps the status.
- **No redirects.** A redirect throws `UnexpectedResponseError`, so the API key never goes to
  another host.
- **Certificates are always checked.** `ClientOptions::ca_file` names other certificates to trust.
  There is no setting that turns the check off.

## Time limits and name lookups

`ClientOptions::timeout`, `api_timeout`, `pdp_timeout` and `Client::with_timeout` set the time
limit. The time that the PDP may wait for a change (`SyncWait`) is added to it.

A host name can have several addresses. If one does not work, libcurl tries the others within the
same attempt.

libcurl looks a name up in a thread of its own, because the system has no way to stop a lookup. If
the time limit or `close()` ends the call before the lookup, this thread stays until the system
gives up. So don't unload a library that holds the SDK while the program goes on. A libcurl that is
built with c-ares, such as the one of Alpine, needs no such thread.

## What is sent again

A call is sent again up to three times, or as often as `RetryPolicy::max_retries` says. Each
operation has one of these rules:

| Operations | Sent again after |
| --- | --- |
| Reads, every call that removes something, all checks and AuthZEN, and these writes: `groups().assign_role_to_group`, `groups().assign_user_to_group`, `pdps().refresh`, `pdps().refresh_pdp`, `relationship_tuples().bulk_create`, `relationship_tuples().create`, `resource_instances().bulk_replace`, `resource_roles().update_role_derivation_conditions`, `resources().replace`, `role_assignments().assign`, `role_assignments().bulk_assign`, `roles().bulk_replace`, `users().assign_role`, `users().bulk_replace` | Status 429, 500, 502, 503 or 504, and a connection that failed. Status 409 too, if an earlier attempt may have done the work |
| `users().sync` | The same, and each status 409 |
| Every other call that creates or changes something, `groups().join_group`, and the decisions on access requests and operation approvals | Status 429 only: the server did not do the work |
| `api_keys().rotate_secret` | Nothing |

- The wait before the next attempt is random. It is at most 200 ms after the first one, twice as
  long after each further one, and never above `RetryPolicy::max_backoff`.
- If the reply has `Retry-After`, the wait is that long. After more than 60 seconds, or more time
  than the call has left, the call throws the error at once.
- If an earlier attempt to delete one object by its key may have done the work, a reply that the
  object is not there counts as success. The same is true for `tenants().remove_user`.
- Every other removal takes a struct or a list. These throw `NotFoundError` then, although an
  earlier attempt may have done the work: `condition_set_rules().remove`,
  `policy_guards().delete_rule`, `policy_guards().disassociate_project`,
  `resource_roles().delete_role_derivation`, `role_assignments().unassign`,
  `tenants().bulk_delete` and `users().unassign_role`. `groups().remove_role_from_group` can throw
  it or succeed. The others succeed, because they skip what is not there.
- A time limit, `close()`, a body that is too large, and a proxy that asks for a password end the
  call.

## Proxies

| | `ClientOptions::proxy` is set | It is not set |
| --- | --- | --- |
| The API, or a PDP on another host | That proxy, also if `NO_PROXY` names the host | `https:` URLs use `https_proxy`, `all_proxy` and `no_proxy` of the environment. `http:` URLs connect directly |
| A PDP on `localhost`, `127.0.0.0/8` or `[::1]` | Directly | Directly |

An API URL on this machine connects directly too, unless `ClientOptions::proxy` is set.

- With an `https:` URL, the proxy never sees the API key: it only opens a tunnel. With an `http:`
  URL it sees everything. That is why the proxy of the environment is not used for `http:` URLs.
- Write the user name and the password percent-encoded into the URL, such as
  `http://user:p%40ss@proxy.example.com:3128` for the password `p@ss`. No error shows them.
- Always write the port. Without one, libcurl uses 1080, or 443 for a proxy with an `https:` URL.
- A proxy that asks for a password gives a `ConnectionError` that says so.
- If no reply comes, the error says which proxy to check: that of `ClientOptions::proxy`, or the
  variable of the environment, such as `HTTPS_PROXY`. It never shows the value of the variable,
  because a password can be in it.

## Closing and cancelling

`Client::with_scope` and `Client::with_timeout` return a view: a client with the connections of the
client that it came from.

| Closed | Its own calls | Calls of its views | Connections |
| --- | --- | --- | --- |
| The first client, or a copy of it | End | End | Closed |
| A view | End | Go on | Stay open |

A call that a close ends throws `ConnectionError`. A later call throws `std::logic_error`. A view of
a view belongs to the first client, so closing the view in between does not end it. To cancel one
call, make it with a view and close the view in another thread.

## Processes and signals

- A client does not survive `fork()`. Create it in the child.
- The SDK does not change how the process handles signals. A library for TLS can raise `SIGPIPE`
  when the server has closed a connection, so a server process on Linux should ignore this signal.
- The first client starts libcurl with `curl_global_init`. If `curl --version` does not show
  `threadsafe`, create that client before another thread uses libcurl. The SDK never calls
  `curl_global_cleanup`.

## Load

`permit_load` measures the HTTP client alone, without retries:

```bash
cmake -B build/load -DCMAKE_BUILD_TYPE=Release
cmake --build build/load --target permit_load
build/load/tests/permit_load
```

Measured on 2026-12-25 with libcurl 8.7.1 on an Apple M5 Pro with 15 processors, macOS 27.0.1. Other
work was running, with a load average of about 40. The server is one thread of the same program, so
the numbers have its time in them too. Do not read them as limits.

### Many callers

Each caller sends 100 checks, one after the other. A warm-up does the same before. Each cell is the
range of three rounds.

| Callers | Checks in a round | Failed | New connections | Checks/s | p50 ms | p99 ms |
| --- | --- | --- | --- | --- | --- | --- |
| 64 | 6,400 | 0 | 0 | 38573-49159 | 1.0-1.2 | 3.4-6.3 |
| 200 | 20,000 | 0 | 0 | 14813-23614 | 4.5-5.3 | 46-153 |

The warm-up opened one connection for each caller. A client opens as many as it has calls at the
same moment, so in another run one of the 64 callers opened its connection only after the warm-up.

In that run, 311 and 152 of the 20,000 checks of two warm-ups with 200 callers failed. macOS lets
128 connections wait until a server accepts them, and breaks those above. The same happens without
libcurl. With retries on, a check is sent again. The 200 connections of the other warm-ups all
worked.

### Idle connections that the server closes

100 callers have one idle connection each. The server closes all of them, and each caller then sends
one check. The program does this 10 times.

| Wait after the close | Failed |
| --- | --- |
| 0 ms | 0 of 1,000 |
| 50 ms | 0 of 1,000 |

libcurl looks at a connection right before it uses it, and opens a new one if the server has closed
it. libcurl 8.22 and 8.23 do not look at one that was used less than a second ago, so with them the
SDK looks itself. A request can still meet a connection that ends at the same moment. A check is
then sent again. A create throws `ConnectionError`, because the server may have done the work.
