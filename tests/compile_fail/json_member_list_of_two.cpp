#include <permit/json.h>

int main() {
#ifdef PERMIT_BAD_LINE
  const permit::JsonObject value = {{"tags", {"a", "b"}}};
#else
  const permit::JsonObject value = {{"tags", permit::JsonArray{"a", "b"}}};
#endif
  return value.empty() ? 1 : 0;
}
