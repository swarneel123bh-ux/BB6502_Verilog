// ==========================================================================
// exit_test.c — demo exit; The infinite loop should not run more than twice
// ==========================================================================
#include "include/syslib.h"

int main(void) {
  int i = 0;

  while (1) {
    fputs("i=", stdout);
    putchar(i + '0');
    puts("");
    i++;
    if (i == 2) {
      puts("Exiting");
      break;
    }
  }
  return 0;
}
