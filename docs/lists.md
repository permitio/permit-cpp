# Lists

Every list has two methods. `list` reads one page, and `all` reads all pages. In the samples,
`client` is a `permit::Client`, and the code includes `<permit/permit.h>`.

## One page

```cpp
permit::UserListOptions options;
options.role = "viewer";
options.page = 1;
options.per_page = 50;

const permit::Page<permit::UserRead> page = client.users().list(options);
for (const permit::UserRead& user : page.items) {
  std::cout << user.key << '\n';
}
std::cout << page.items.size() << " of " << page.total_count.value_or(0) << '\n';
```

- The first page is 1. A page has 30 items if you don't set `per_page`, and at most 100. For role
  assignments, the most is 1000.
- `total_count` and `page_count` are a `std::optional`, because some lists don't have them. For
  role assignments, set `include_total_count` in the options, or use `list_detailed`.
- A page without items means that there are no more.

## All pages

`all` returns a range for a loop. It asks for the next page when the loop gets there:

```cpp
for (const permit::UserRead& user : client.users().all()) {
  std::cout << user.key << ": " << user.email.value_or("no email") << '\n';
}
```

- **Each step can throw**, because it can send a request. Put the `try` around the whole loop.
- **A loop that ends early** reads no more pages than it needs.
- **The largest pages** are read if you don't set `per_page`. The options of `list` work here too,
  and `page` is the page to start from.
- **A second loop** over the same range reads the list again from its start.

To keep the items, copy what you need:

```cpp
std::vector<std::string> keys;
for (const permit::UserRead& user : client.users().all()) keys.push_back(user.key);

std::cout << keys.size() << " users\n";
```

**To delete what you list**, first copy the keys like this, and then delete them in a second loop.
If the loop deletes the items that it reads, later items move to pages that it has read already.

## Filters

A filter that you don't set does not filter:

```cpp
permit::RoleAssignmentListOptions options;
options.tenants = {"acme"};
options.roles = {"viewer", "editor"};

for (const permit::RoleAssignmentRead& held : client.role_assignments().all(options)) {
  std::cout << held.user << " is " << held.role << '\n';
}
```

**An empty list throws** a `std::invalid_argument`, and so does a blank key. If your lookup found no
tenants, the answer is that there are no role assignments, and not all of them. Leave the filter out
only if you want everything.
