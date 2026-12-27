#include <permit/services/pdps.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

}  // namespace

Page<PdpConfigRead> PdpsService::list(const ListOptions& options) const {
  return api_->list<PdpConfigRead>(Call::in_scope(routes::list_pdp_configs), options);
}

Paged<PdpConfigRead> PdpsService::all(const ListOptions& options) const {
  return api_->all<PdpConfigRead>(Call::in_scope(routes::list_pdp_configs), options);
}

PdpDataRefreshResponse PdpsService::refresh(const PdpDataRefreshRequest& request) const {
  Call call = Call::in_scope(routes::refresh_environment_pdp_data);
  call.body = Codec<PdpDataRefreshRequest>::write(request);
  return api_->read<PdpDataRefreshResponse>(call);
}

PdpDataRefreshResponse PdpsService::refresh_pdp(std::string_view pdp_id,
                                                const PdpDataRefreshRequest& request) const {
  Call call = Call::in_scope(routes::refresh_pdp_data, {pdp_id});
  call.body = Codec<PdpDataRefreshRequest>::write(request);
  return api_->read<PdpDataRefreshResponse>(call);
}

}  // namespace permit
