// A library for LD_PRELOAD on Linux. It makes the lookup of the name slow.test take three seconds,
// as with a name server that does not answer.

#include <dlfcn.h>
#include <netdb.h>

#include <chrono>
#include <string_view>
#include <thread>

// The parameters have the names of the GNU C library: clang-tidy compares them with its header.
extern "C" int getaddrinfo(const char* name, const char* service, const addrinfo* req,
                           addrinfo** pai) {
  if (name != nullptr && std::string_view(name) == "slow.test") {
    std::this_thread::sleep_for(std::chrono::seconds(3));
    return EAI_NONAME;
  }
  using Lookup = int (*)(const char*, const char*, const addrinfo*, addrinfo**);
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): dlsym has only one type.
  static const auto next = reinterpret_cast<Lookup>(dlsym(RTLD_NEXT, "getaddrinfo"));
  return next(name, service, req, pai);
}
