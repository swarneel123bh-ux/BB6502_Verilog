// ==========================================================================
// faulttest.c — isolation test. Writes to a virtual page this process does
// not own. The MMU must drop the write and raise NMI, so the kernel prints
// the fault and reboots BEFORE "after" is ever printed. If "after" appears,
// the write got through and isolation is broken.
// ==========================================================================
#include "include/syslib.h"

int main(void) {
	volatile unsigned char *bad = (volatile unsigned char *)0x2000;	// virtual page 8: not ours

	sys_puts("faulttest: before\r\n");
	*bad = 0x55;
	sys_puts("faulttest: after (BAD: the write was not blocked)\r\n");
	while (1) ;
	return 0;
}
