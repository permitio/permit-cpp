#include <permit/secret.h>
#include <iostream>

int main() {
  const permit::Secret secret("a");
#ifdef PERMIT_BAD_LINE
  std::cout << secret;
#else
  std::cout << secret.reveal();
#endif
  return 0;
}
