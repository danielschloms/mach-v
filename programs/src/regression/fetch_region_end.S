// A compressed instruction in the last 2 bytes of an executable region. Open
// bug (TASKS T2.5): MMU::fetch always reads 4 bytes, so this fetch faults
// (and the run ends silently, T2.1). The function is linked at the end of
// ROM (--section-start=.romend=0xffffc, see CMakeLists.txt): c.jr is at
// 0xffffe, the last 2 bytes.

#include "test.h"

START
  CASE_BEGIN(1)
  li s10, 0
  call romend_function
  CHECK(s10, 1, 1)
  CASE_END(1)
  PASS

  .section .romend, "ax"
  .option push
  .option rvc
romend_function:
  c.li s10, 1
  c.jr ra
  .option pop
