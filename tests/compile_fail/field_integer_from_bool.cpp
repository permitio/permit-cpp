#include <permit/field.h>
#include <cstdint>

int main() {
  permit::Field<std::int64_t> field;
#ifdef PERMIT_BAD_LINE
  field = true;
#else
  field = 1;
#endif
  return field.is_set() ? 0 : 1;
}
