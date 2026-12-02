// ==========================================================================
// test_shm_roonly.c — read-only mapping, then a write (test: shm_ro_write)
//
// The shared page (virtual page 8, $2000) is mapped read-only for this
// process. The read must succeed. The write must fault, so the kernel kills
// this process and the "wrote (BAD)" line must never print.
// ==========================================================================
#include "include/syslib.h"

#define SHM ((volatile unsigned char *)0x2000)

int main(void) {
	unsigned char v = *SHM;
	(void)v;
	puts("shm roonly: read ok");
	*SHM = 'X';
	puts("shm roonly: wrote (BAD)");
	for (;;) sched_yield();
	return 0;
}
