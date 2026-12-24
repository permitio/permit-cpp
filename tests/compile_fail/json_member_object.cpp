#include <permit/json.h>

int main() {
#ifdef PERMIT_BAD_LINE
  const permit::JsonObject value = {{"owner", {{"team", "core"}}}};
#else
  const permit::JsonObject value = {{"owner", permit::JsonObject{{"team", "core"}}}};
#endif
  return value.empty() ? 1 : 0;
}
