// nmi.c — MMU fault handler (called from nmi.s)

#include "include/kernel.h"
#include "include/proc.h"
#include "include/page_alloc.h"

// A fault kills the process that caused it. Its pages go back to the pool.
// The message is printed by mark_curr_proc_dead (proc.c). nmi.s then
// schedules the next waiting process.
// Right now the only NMI is an MMU fault, but there may be more later.
void handle_nmi(void) {
	mark_curr_proc_dead();
	free_pages(&plist[plist_idx]);
}
