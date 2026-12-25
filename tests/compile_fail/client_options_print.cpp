#include <permit/client_options.h>
#include <iostream>

int main() {
  permit::ClientOptions options;
  options.api_key = "a";
#ifdef PERMIT_BAD_LINE
  std::cout << options;
#else
  std::cout << options.api_key.has_value();
#endif
  return 0;
}
