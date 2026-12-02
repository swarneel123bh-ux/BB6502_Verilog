// ==========================================================================
// test_shm_writer.c — shared-memory writer (test: shm_share, shm_ro_write)
//
// Writes a letter into the shared page (virtual page 8, $2000) every round
// and prints what it wrote. The kernel maps that page read-write for this
// process. Keeps running after the other test process is killed, which the
// test checks.
// ==========================================================================
#include "include/syslib.h"

#define SHM ((volatile unsigned char *)0x2000)

int main(void) {
	unsigned char n = 0;
	for (;;) {
		unsigned char c = 'A' + (n % 10);
		*SHM = c;
		fputs("shm writer: wrote ", stdout);
		putchar(c);
		puts("");
		n++;
		sched_yield();
	}
	return 0;
}
