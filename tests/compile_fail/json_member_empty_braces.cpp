#include <permit/json.h>

int main() {
#ifdef PERMIT_BAD_LINE
  const permit::JsonObject value = {{"owner", {}}};
#else
  const permit::JsonObject value = {{"owner", permit::JsonObject{}}};
#endif
  return value.empty() ? 1 : 0;
}
