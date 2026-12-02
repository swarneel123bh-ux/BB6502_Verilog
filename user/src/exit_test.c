// ==========================================================================
// exit_test.c — demo sys_exit; The infinite loop should not run more than twice
// ==========================================================================
#include "include/syslib.h"

int main(void) {
  int i = 0;

  while (1) {
    sys_puts("i=");
    sys_putc(i + '0');
    sys_puts("\r\n");
    i++;
    if (i == 2) {
      sys_puts("Exiting\r\n");
      break;
    }
  }
  return 0;
}
