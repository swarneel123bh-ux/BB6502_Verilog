// ==========================================================================
// proc.h — process table and scheduler API (proc.c, yield.s)
// The PROCESS layout is mirrored by offsets in yield.s; change both.
// ==========================================================================
#ifndef PROC_H
#define PROC_H

#include <stdint.h>

#define PROC_STATE_EXITED 	0
#define PROC_STATE_WAITING 	1
#define PROC_STATE_RUNNING 	2
#define PROC_STATE_KILLED		3
// NEED TO ADD MORE STATES FOR MULTITASKING

#define PROC_NAME_MAX 8

typedef struct process_struct {
  uint8_t state, exit_code, lba, nblocks;
  char name[PROC_NAME_MAX+1];   // offsets 4..12
  uint8_t SP;                   // offset 13
  uint8_t mmu_ppn_table[32];    // offsets 14..45 (one per 1 KB virtual page)
  uint8_t A, X, Y;							// offsets 46, 47, 48
  uint32_t mmu_ubits;						// mmu user accessible bitmaps
  uint32_t mmu_wbits;						// mmu user writable bitmaps
  uint8_t _pad[7];             // pad to 64 (yield.s: PROC_SIZE_SHIFT = 6)
} PROCESS;
// Compile-time check: yield.s indexes plist with plist_idx << 6
// (the comparison is constant on purpose, so silence cc65's warning about it)
#pragma warn (const-comparison, push, off)
typedef char _proc_size_check[1 - 2 * (sizeof(PROCESS) != 64)];
#pragma warn (const-comparison, pop)
extern PROCESS plist[4];	// only 4 for now, later redefine to 8
extern uint8_t block_buf[512];
extern uint8_t plist_idx;
extern uint8_t nprocs;

void process_init(void);
void dispatch_current_process(void);
// Loads a BBX program into a new slot and marks it WAITING. Returns the slot
// number (0..3), or SPAWN_FAILED.
#define SPAWN_FAILED 0xFF
uint8_t spawn_bbx(uint32_t lba, uint16_t nblocks);
void schedule_process(void);	// For now, unused
extern void sched_start(void);
void mark_curr_proc_dead(void);	// proc.c: state -> KILLED, prints the process index
// void process_set_current(uint8_t index);
// Assembly functions
//extern void process_save(PROCESS* p);
//extern void process_restore(PROCESS* p);

#endif
