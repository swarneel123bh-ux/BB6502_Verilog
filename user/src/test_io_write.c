// ==========================================================================
// test_io_write.c — user write to the I/O window (test: io_write)
//
// $8000 is the ACIA data register. User code must never reach it: the write
// must fault and kill this process, and "after (BAD)" must never print.
// ==========================================================================
#include "include/syslib.h"

#define ACIA_DATA ((volatile unsigned char *)0x8000)

int main(void) {
	sys_puts("io write: before\r\n");
	*ACIA_DATA = 'Z';
	sys_puts("io write: after (BAD)\r\n");
	for (;;) sys_yield();
	return 0;
}
