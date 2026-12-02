// ==========================================================================
// disktest.c — test process for block_read
//
// Reads disk sector 0 (the FAT32 boot sector) and prints the call's return
// value and bytes 510/511, then PASS or FAIL. Expected:
//         disktest: ret=00 sig=55 AA PASS
// Afterwards it only yields, so the other processes keep running.
// ==========================================================================
#include "include/syslib.h"
#include <stdint.h>

// Must not cross a 1 KB virtual page: the kernel translates only the start
// address (check _buf in build/disktest.dbg; it sits just above $1000).
static uint8_t buf[512];

static void puthex(uint8_t b) {
	static const char hex[] = "0123456789ABCDEF";
	putchar(hex[b >> 4]);
	putchar(hex[b & 0x0F]);
}

int main(void) {
	uint8_t r = block_read(0, buf);

	fputs("        disktest: ret=", stdout);
	puthex(r);
	fputs(" sig=", stdout);
	puthex(buf[510]);
	putchar(' ');
	puthex(buf[511]);
	if (r == 0 && buf[510] == 0x55 && buf[511] == 0xAA)
		puts(" PASS");
	else
		puts(" FAIL");

	while (1) {
		sched_yield();
	}
	return 0;
}
