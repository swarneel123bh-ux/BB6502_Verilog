
#include "include/syslib.h"


int main(void) {
	while (1) {
		puts("idle...");
		sched_yield();
	}
	return 0;
}
