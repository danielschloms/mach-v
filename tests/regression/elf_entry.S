// The entry address of this program is odd (--entry, see CMakeLists.txt), which
// no RISC-V instruction can have: the ELF loader must reject the program. It
// was executed from there.

#include "test.h"

START
  PASS
