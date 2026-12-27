#include <permit/field.h>
#include <string>

int main() {
  permit::Field<std::string> field;
#ifdef PERMIT_BAD_LINE
  field = {};
#else
  field = "";
#endif
  return field.is_set() ? 0 : 1;
}
