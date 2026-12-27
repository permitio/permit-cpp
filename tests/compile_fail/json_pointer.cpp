#include <permit/json.h>

int main() {
  const int number = 1;
#ifdef PERMIT_BAD_LINE
  const permit::Json value(&number);
#else
  const permit::Json value(number);
#endif
  return value.is_null() ? 1 : 0;
}
