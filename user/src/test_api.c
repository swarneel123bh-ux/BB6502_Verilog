// ==========================================================================
// test_api.c — the renamed user API (test: api)
//
// No input is queued, so getchar_nb() must return -1. Then exit(7) must end
// the process with code 7; "api: BAD" must never print.
// ==========================================================================
#include "include/syslib.h"

int main(void) {
	int c;

	puts("api: start");
	c = getchar_nb();
	if (c == -1) puts("api: nb=-1");
	else         puts("api: nb=key (BAD)");

	putchar('Q');
	putchar('\n');

	puts("api: exiting");
	exit(7);
	puts("api: BAD");
	return 0;
}
