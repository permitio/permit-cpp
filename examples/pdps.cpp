// Lists the PDPs of the environment, and tells them to read all their data again. PERMIT_API_KEY
// has an API key with write access.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/pdps.h>

int main() {
  try {
    const permit::Client client;
    const permit::PdpsService pdps = client.pdps();

    for (const permit::PdpConfigRead& pdp : pdps.all()) {
      std::cout << "Found the PDP " << pdp.name.value_or(pdp.id) << '\n';
    }

    // Returns at once. The PDPs read their data after that.
    permit::PdpDataRefreshRequest request;
    request.reason = "The staff list changed";
    const permit::PdpDataRefreshResponse refresh = pdps.refresh(request);
    std::cout << "Told " << refresh.pdp_ids.size() << " to refresh\n";
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
