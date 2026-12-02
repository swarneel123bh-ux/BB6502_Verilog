//=========================================================================
// hello.c — demo process 1: prints a counter and yields, forever
// ==========================================================================
#include "include/syslib.h"

int main(void) {
  int i = 0;
  while (1) {
    fputs("Proc1:", stdout);
    putchar('0' + i % 10);
    puts("");
    i++;
    // sched_yield();
  }
  // exit(0);
  return 0;
}
