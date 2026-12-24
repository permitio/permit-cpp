#include <permit/field.h>

int main() {
  permit::Field<bool> field;
#ifdef PERMIT_BAD_LINE
  field = 1;
#else
  field = true;
#endif
  return field.is_set() ? 0 : 1;
}
