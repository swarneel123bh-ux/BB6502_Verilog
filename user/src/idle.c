
#include "include/syslib.h"


int main(void) {
	while (1) {
		sys_puts("idle...\n");
		sys_yield();
	}
	return 0;
}
