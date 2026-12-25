#include "client/client_state.h"

#include <random>
#include <string>
#include <utility>

#include "core/curl_transport.h"
#include "core/endpoint.h"
#include "generated/routes.h"

namespace permit::detail {
namespace {

double random_value() {
  thread_local std::mt19937_64 engine{std::random_device{}()};
  return std::uniform_real_distribution<double>(0.0, 1.0)(engine);
}

std::unique_ptr<Transport> transport_to(const Endpoint& endpoint, const Settings& settings) {
  return std::make_unique<CurlTransport>(TransportSettings{
      proxy_for(endpoint, !settings.proxy.empty()), settings.proxy, settings.ca_file});
}

View first_view(const Settings& settings) {
  auto scope = settings.scope ? std::make_shared<ScopeSource>(*settings.scope)
                              : std::make_shared<ScopeSource>();
  return {std::make_shared<Lifetime>(),
          std::move(scope),
          settings.api_timeout,
          settings.pdp_timeout,
          false,
          settings.wait_for_sync};
}

std::shared_ptr<const SharedParts> parts_of(Settings settings, std::unique_ptr<Transport> api,
                                            std::unique_ptr<Transport> pdp,
                                            std::function<double()> random) {
  Retries retries(settings.retry, std::move(random));
  Log log(settings.logger);
  return std::make_shared<const SharedParts>(SharedParts{
      std::move(settings), std::move(api), std::move(pdp), std::move(retries), std::move(log)});
}

}  // namespace

ClientState::ClientState(Settings settings, std::unique_ptr<Transport> api,
                         std::unique_ptr<Transport> pdp, std::function<double()> random)
    : shared_(parts_of(std::move(settings), std::move(api), std::move(pdp), std::move(random))),
      view_(first_view(shared_->settings)),
      is_first_(true),
      caller_(std::make_shared<const HttpCaller>(shared_, view_)) {
  for (const std::string& warning : shared_->settings.warnings) shared_->log.warning(warning);
}

ClientState::ClientState(std::shared_ptr<const SharedParts> shared, View view)
    : shared_(std::move(shared)),
      view_(std::move(view)),
      is_first_(false),
      caller_(std::make_shared<const HttpCaller>(shared_, view_)) {}

Scope ClientState::scope() const {
  caller_->require_open();
  return caller_->scope(caller_->deadline(Call::to_api(routes::get_api_key_scope)));
}

std::shared_ptr<ClientState> ClientState::with_scope(const Scope& scope) const {
  caller_->require_open();
  require_scope("with_scope: ", scope);
  View view = view_;
  view.lifetime = std::make_shared<Lifetime>(view_.lifetime);
  view.scope = std::make_shared<ScopeSource>(scope);
  view.is_in_other_scope = true;
  return std::make_shared<ClientState>(shared_, std::move(view));
}

std::shared_ptr<ClientState> ClientState::with_timeout(std::chrono::milliseconds timeout) const {
  caller_->require_open();
  require_positive("with_timeout: the timeout", timeout);
  View view = view_;
  view.lifetime = std::make_shared<Lifetime>(view_.lifetime);
  view.api_timeout = timeout;
  view.pdp_timeout = timeout;
  return std::make_shared<ClientState>(shared_, std::move(view));
}

void ClientState::close() const noexcept {
  view_.lifetime->close();
  shared_->api->wake();
  shared_->pdp->wake();
  if (!is_first_) return;
  shared_->api->close_idle();
  shared_->pdp->close_idle();
}

std::shared_ptr<ClientState> open_client(const ClientOptions& options) {
  Settings settings = read_settings(options, read_variable);
  const bool needs_tls = settings.api.is_https() || settings.pdp.is_https();
  require_curl(curl_features(), {needs_tls, settings.has_https_proxy});
  std::unique_ptr<Transport> api = transport_to(settings.api, settings);
  std::unique_ptr<Transport> pdp = transport_to(settings.pdp, settings);
  return std::make_shared<ClientState>(std::move(settings), std::move(api), std::move(pdp),
                                       random_value);
}

}  // namespace permit::detail
