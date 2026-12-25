#include <permit/json.h>

int main() {
#ifdef PERMIT_BAD_LINE
  const permit::Json value = {"a"};
#else
  const permit::Json value = permit::JsonArray{"a"};
#endif
  return value.is_null() ? 1 : 0;
}
