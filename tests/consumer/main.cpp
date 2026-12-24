#include <permit/version.h>

#include <iostream>

int main() {
  std::cout << "Permit SDK " << permit::version << '\n';
  return std::cout.good() ? 0 : 1;
}
