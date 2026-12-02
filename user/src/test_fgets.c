// ==========================================================================
// test_fgets.c — line input with fgets (test: fgets)
//
// The input is "abcdefghijklmnop\r" + "xy\bz\r" (see tests/fgets.test).
// The buffer has 8 bytes, so each fgets() call stores at most 7 characters:
//   call 1 -> "abcdefg"    call 2 -> "hijklmn"    call 3 -> "op\n"
// Then backspace: "xy" + BS + "z" + CR -> "xz\n" (call 4).
// Each result is printed between [ ] so the checks can see where it starts
// and ends. (Typed characters are echoed too, but without brackets.)
// ==========================================================================
#include "include/syslib.h"

static char buf[8];

static void show(const char *s) {
	putchar('[');
	fputs(s, stdout);
	putchar(']');
	putchar('\n');
}

int main(void) {
	int i;
	for (i = 0; i < 4; i++) {
		if (fgets(buf, sizeof buf, stdin) == NULL) {
			puts("fgets: refused (BAD)");
			return 1;
		}
		show(buf);
	}
	puts("fgets: done");
	return 0;
}
