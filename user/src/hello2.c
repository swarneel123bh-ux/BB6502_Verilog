// ==========================================================================
// hello2.c — demo process 2: same as hello.c, indented output
// ==========================================================================
#include "include/syslib.h"

int main(void) {
	int i = 0;
	while (1) {
		fputs("    Proc2:", stdout);
		putchar('0' + i % 10);
		puts("");
		i ++;
		// sched_yield();
	}
  exit(0);
  return 0;
}
