# Logging

The client logs nothing until you set a logger. A logger is a function that gets a level and a line,
so it works with every log library:

```cpp
permit::ClientOptions options;
options.logger = [](permit::LogLevel level, std::string_view line) {
  const char* name = level == permit::LogLevel::warning ? "warning" : "debug";
  std::clog << name << ": " << line << '\n';
};
const permit::Client client(options);

if (client.check("alice", "read", "document")) std::cout << "Allowed\n";
```

It writes:

```text
debug: check POST /allowed 200 12 ms attempt 1
Allowed
```

## Levels

| Level | Lines |
| --- | --- |
| `debug` | One for each request, also for those that are repeats |
| `warning` | A setting that looks wrong, when you create the client: an `http:` URL for the Permit API on another host, or `facts_via_pdp` with the cloud PDP |

An error is not logged, because the call throws it. Log it where you catch it, and only once.

## The line of a request

It has the name of the call, the method, the path, the result, the time and the number of the
attempt:

- **The path** is a pattern, such as `/v2/facts/{proj_id}/{env_id}/users/{user_id}`. No key of a
  user or of an object is in it.
- **The result** is the status. If no reply came, it is a word: `timeout`, `lost`, `not_sent` if the
  request never left this machine, `closed`, `too_large`, or `proxy_password` if a proxy asks for
  one.

A repeat has the same call with the next number:

```cpp
permit::ClientOptions options;
options.logger = [](permit::LogLevel, std::string_view line) { std::clog << line << '\n'; };
const permit::Client client(options);

static_cast<void>(client.users().get("alice"));
```

```text
get_api_key_scope GET /v2/api-key/scope 200 40 ms attempt 1
get_user GET /v2/facts/{proj_id}/{env_id}/users/{user_id} 503 21 ms attempt 1
get_user GET /v2/facts/{proj_id}/{env_id}/users/{user_id} 200 35 ms attempt 2
```

## Rules for a logger

- **Threads.** Several threads can call it at the same time. The usual log libraries allow that.
  `std::clog` allows it too, but can mix the text of two lines.
- **Time.** The call waits until the logger returns, so it should not block.
- **Exceptions.** The client ignores an exception of the logger, so a full disk never changes the
  result of a check.
- **The line** is valid only until the logger returns. Copy it if you keep it.

## Secrets and personal data

No line has the API key, a header, a query or a body. The text of an exception has no secret either.
It has the answer of the API, which can name a user.

Your own code can also write personal data. `<<` prints an object of the API with `[REDACTED]` in
place of emails, names and attributes, and a client only with its addresses:

```cpp
const permit::UserRead alice = client.users().get("alice");
std::clog << "read the user " << alice.key << '\n';
```

The key is the best thing to log, if it says nothing about the person. See
[Personal data and secrets](users-and-roles.md#personal-data-and-secrets).
