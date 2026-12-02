// ==========================================================================
// test_io_read.c — user read from the I/O window (test: io_read)
//
// Reading $8000 (the ACIA data register) would consume a keypress from the
// kernel. User code must not do it: the read must fault and kill this
// process, and "after (BAD)" must never print.
// ==========================================================================
#include "include/syslib.h"

#define ACIA_DATA ((volatile unsigned char *)0x8000)

int main(void) {
	unsigned char v;
	puts("io read: before");
	v = *ACIA_DATA;
	(void)v;
	puts("io read: after (BAD)");
	for (;;) sched_yield();
	return 0;
}
