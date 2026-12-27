// Lets the Permit proxy call a service with its token, for users who may read a document. It needs
// PERMIT_API_KEY, and an environment without a proxy config `reports`: the example deletes the one
// that it created.

#include <exception>
#include <iostream>
#include <vector>

#include <permit/client.h>
#include <permit/services/proxy_configs.h>

int main() {
  try {
    const permit::Client client;
    const permit::ProxyConfigsService configs = client.proxy_configs();

    permit::MappingRule rule(permit::MappingRuleHttpMethod::get,
                             "https://reports.example.com/documents", "document");
    rule.action = "read";
    permit::ProxyConfigCreate reports("reports", "Reports");
    // In your code, read the token of the service from a safe place.
    reports.secret = permit::ProxyConfigSecret::bearer("token of the service");
    reports.mapping_rules = std::vector<permit::MappingRule>{rule};

    for (const permit::MappingRule& mapped : configs.create(reports).mapping_rules) {
      std::cout << mapped.http_method << ' ' << mapped.url << " needs "
                << mapped.action.value().value_or("no action") << " on " << mapped.resource << '\n';
    }

    configs.remove("reports");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
