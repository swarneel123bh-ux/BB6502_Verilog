// ==========================================================================
// test_harness.c — isolation tests for the kernel
//
// Compiled into every kernel build, but it only does anything when the
// build defines TEST (make TEST=<name>, see tests/README.md). With TEST set,
// main.c calls test_spawn() instead of the demo spawns. test_spawn starts
// the test's processes and sets up any shared mappings by hand.
//
// The test programs use the virtual address $2000 (virtual page 8). The
// shared physical page below is one no test process is given by the
// allocator, so mapping it into two processes is the test's doing.
// ==========================================================================
#include <stdint.h>
#include "include/kernel.h"
#include "include/proc.h"
#include "include/page_alloc.h"

#ifdef TEST

#define TEST_VPAGE 8     // $2000: the address the test programs use
#define TEST_PPN   20    // physical page shared between test processes

// Map virtual page vpage to physical page ppn with the given rights. Writes
// the process table; the bits reach the MMU when the process is scheduled.
static void map_page(PROCESS *p, uint8_t vpage, uint8_t ppn, uint8_t u, uint8_t w) {
	uint32_t bit = (uint32_t)1 << vpage;
	p->mmu_ppn_table[vpage] = ppn;
	if (u) p->mmu_ubits |= bit; else p->mmu_ubits &= ~bit;
	if (w) p->mmu_wbits |= bit; else p->mmu_wbits &= ~bit;
}

void test_spawn(void) {
	// Slot 0 is the idle process in every test (it must never be killed)
	spawn_bbx(150, 1);

#if defined(TEST_faulttest)
	// An unowned write: the process must be killed, and "after" never prints
	spawn_bbx(240, 1);	// plist[1]: faulttest

#elif defined(TEST_shm_share)
	// Writer (read-write) and reader (read-only) share one page
	spawn_bbx(240, 2);	// plist[1]: test_shm_writer (525 bytes: 2 sectors)
	spawn_bbx(250, 1);	// plist[2]: test_shm_reader
	map_page(&plist[1], TEST_VPAGE, TEST_PPN, 1, 1);
	map_page(&plist[2], TEST_VPAGE, TEST_PPN, 1, 0);

#elif defined(TEST_exit)
	// exit_test exits with code 7 after two lines; hello must keep running
	spawn_bbx(250, 1);	// plist[1]: exit_test
	spawn_bbx(200, 2);	// plist[2]: hello (2 sectors)

#elif defined(TEST_shm_ro_write)
	// Writer (read-write) and a process that only has read rights on the
	// shared page. Its write must fault and kill it; the writer must go on.
	spawn_bbx(240, 2);	// plist[1]: test_shm_writer (525 bytes: 2 sectors)
	spawn_bbx(250, 1);	// plist[2]: test_shm_roonly
	map_page(&plist[1], TEST_VPAGE, TEST_PPN, 1, 1);
	map_page(&plist[2], TEST_VPAGE, TEST_PPN, 1, 0);

#elif defined(TEST_io_write) || defined(TEST_io_read)
	// A user program that touches the I/O window, and hello as a survivor
	spawn_bbx(240, 1);	// plist[1]: test_io_write or test_io_read
	spawn_bbx(200, 2);	// plist[2]: hello (2 sectors)

#elif defined(TEST_fgets)
	// One process reads lines from the keyboard (see tests/fgets.test)
	spawn_bbx(240, 2);	// plist[1]: test_fgets (2 sectors)

#elif defined(TEST_api)
	// The user API: getchar_nb, puts, putchar and exit(7) (see tests/api.test)
	spawn_bbx(240, 1);	// plist[1]: test_api

#elif defined(TEST_string)
	// strcmp and strtok on the target (see tests/string.test)
	spawn_bbx(240, 4);	// plist[1]: test_string (1725 bytes: 4 sectors)

#elif defined(TEST_spawn)
	// spawn from user mode: test_spawn fills slots 2 and 3 with hello
	// (see tests/spawn.test)
	spawn_bbx(240, 2);	// plist[1]: test_spawn (2 sectors)

#elif defined(TEST_wnoread)
	// Write right without the user (read) right: any access must fault
	spawn_bbx(240, 1);	// plist[1]: test_wnoread
	map_page(&plist[1], TEST_VPAGE, TEST_PPN, 0, 1);

#else
#error "TEST is set to a name test_harness.c does not know"
#endif
}

#endif
