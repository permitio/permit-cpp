#include <permit/permit.h>

#include <exception>
#include <iostream>

/// Asks a PDP that is not there. That needs every header, the library and its libcurl.
int main() {
  try {
    permit::ClientOptions options;
    options.api_key = "permit_key_of_nobody";
    options.pdp_url = "http://127.0.0.1:1";
    options.retry.max_retries = 0;
    const bool allowed = permit::Client(options).check("anna", "read", "document");
    std::cerr << "There is no PDP, and the decision was " << allowed << '\n';
  } catch (const permit::ConnectionError& error) {
    std::cout << "Permit SDK " << permit::version << ": " << error.what() << '\n';
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
  }
  return 1;
}
