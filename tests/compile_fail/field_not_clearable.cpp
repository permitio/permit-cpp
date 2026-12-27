#include <permit/field.h>
#include <string>

int main() {
#ifdef PERMIT_BAD_LINE
  permit::Field<std::string> field;
#else
  permit::ClearableField<std::string> field;
#endif
  field = nullptr;
  return field.is_null() ? 0 : 1;
}
