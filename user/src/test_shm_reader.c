// ==========================================================================
// test_shm_reader.c — shared-memory reader (test: shm_share)
//
// Reads the shared page (virtual page 8, $2000) every round and prints the
// letter it saw. The kernel maps that page read-only for this process, so
// reads succeed and the values come from the writer.
// ==========================================================================
#include "include/syslib.h"

#define SHM ((volatile unsigned char *)0x2000)

int main(void) {
	for (;;) {
		unsigned char v = *SHM;
		fputs("shm reader: got ", stdout);
		putchar(v);
		puts("");
		sched_yield();
	}
	return 0;
}
