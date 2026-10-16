#include "doomgeneric/doomgeneric/doomgeneric.h"

#ifndef WAD_PATH
#error Must define WAD_PATH
#endif

int main(void) {

  // Hardcode argc/argv for now
  static char *argv[] = {
      (char *)"doom",
      (char *)"-iwad",
      (char *)WAD_PATH,
      NULL,
  };
  const int argc = 3;

  doomgeneric_Create(argc, argv);

  while (1) {
    doomgeneric_Tick();
  }

  return 0;
}
