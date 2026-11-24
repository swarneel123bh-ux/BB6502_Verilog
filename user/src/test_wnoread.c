// ==========================================================================
// test_wnoread.c — write without read rights (test: wnoread)
//
// Virtual page 8 ($2000) is mapped with the write bit set and the user
// (read) bit clear. A write needs both bits on this MMU, so the write must
// fault and the kernel must kill this process. "after (BAD)" must never print.
// ==========================================================================
#include "include/syslib.h"

#define SHM ((volatile unsigned char *)0x2000)

int main(void) {
	sys_puts("wnoread: before\r\n");
	*SHM = 'X';
	sys_puts("wnoread: after (BAD)\r\n");
	for (;;) sys_yield();
	return 0;
}
