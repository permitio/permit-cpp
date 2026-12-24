#include <nlohmann/json.hpp>

static_assert(NLOHMANN_JSON_VERSION_MAJOR > 3 ||
                  (NLOHMANN_JSON_VERSION_MAJOR == 3 && NLOHMANN_JSON_VERSION_MINOR >= 12),
              "the SDK needs nlohmann/json 3.12.0 or later");
