// ==========================================================================
// test_spawn.c — the spawn syscall (test: spawn)
//
// Runs in slot 1, with idle in slot 0. Spawns hello (LBA 200, 2 sectors)
// into slots 2 and 3, then checks that spawn returns -1 for bad arguments
// and once the table is full. Then it yields forever, so the two hellos run.
// ==========================================================================
#include "include/syslib.h"

static void report(const char *what, int slot) {
	fputs(what, stdout);
	if (slot == -1) {
		puts("-1");
	} else {
		putchar('0' + slot);
		puts("");
	}
}

int main(void) {
	puts("spawn: start");
	report("spawn: zero blocks=", spawn(200, 0));
	report("spawn: lba 300=", spawn(300, 1));
	report("spawn: first=", spawn(200, 2));
	report("spawn: second=", spawn(200, 2));
	report("spawn: full=", spawn(200, 2));
	puts("spawn: done");
	for (;;) sched_yield();
	return 0;
}
