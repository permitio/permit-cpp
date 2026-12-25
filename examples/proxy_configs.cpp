// Gets the service `proxy_configs` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/proxy_configs.h>

int main() {
  try {
    const permit::Client client;
    const permit::ProxyConfigsService proxy_configs = client.proxy_configs();
    static_cast<void>(proxy_configs);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
