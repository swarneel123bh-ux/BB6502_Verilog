// ==========================================================================
// proc.c — process table, round-robin scheduler, BBX loader
//
// plist[] holds up to 4 PROCESS entries (64 bytes each, layout shared
// with yield.s). spawn_bbx loads a program from disk, builds an RTI frame
// on its stack page and marks it WAITING. schedule_process picks the next
// WAITING process after plist_idx. The context switch itself is in yield.s.
//
// Memory (1 KB MMU pages, 32 per address space): spawn_bbx gets the
// process's own physical pages from the page allocator (page_alloc.c):
// one for virtual page 0 (zero page and hardware stack), then the program
// image and its cc65 stack from virtual page 4 ($1000). Only those pages
// get user and write rights, so a process can't reach another process's
// pages or the kernel's.
// ==========================================================================
#include <stdint.h>
#include "include/proc.h"
#include "include/kernel.h"
#include "include/devices.h"
#include "include/page_alloc.h"

uint8_t nprocs;
uint8_t plist_idx;
// The process table and the disk buffer live in the kernel's high page
// ($7000+, segment KHIBSS in kernel.cfg) to keep page 0 free for code.
#pragma bss-name (push, "KHIBSS")
PROCESS plist[4];                 // 4 x 64 B
uint8_t block_buf[512];           // shared disk buffer (was two separate 512B bufs)
#pragma bss-name (pop)

void mark_curr_proc_dead(void) {
	plist[plist_idx].state = PROC_STATE_KILLED;
	k_print("Killed process ");
	k_puthex(plist_idx);
	k_print("\n");
	return;
}

// Slot 0 is the idle process. It runs only when no other process is WAITING:
// round-robin over slots 1..nprocs-1, and fall back to slot 0.
void schedule_process(void) {
  uint8_t i, start, idx;
  uint8_t others = nprocs - 1;          // number of slots 1..nprocs-1

  if (others > 0) {
    // Position of plist_idx within 1..others (0 means we were idle)
    start = (plist_idx == 0) ? 0 : plist_idx - 1;
    for (i = 1; i <= others; i++) {
      idx = 1 + ((start + i) % others);
      if (plist[idx].state == PROC_STATE_WAITING) {
        plist_idx = idx;
        return;
      }
    }
  }

  plist_idx = 0;                        // nothing else waiting: idle
}

// Returns the new process's slot number, or SPAWN_FAILED (proc.h).
uint8_t spawn_bbx(uint32_t lba, uint16_t nblocks) {
  PROCESS *p;
  uint16_t b, entry, virt_addr, phys, stack_top;
  uint8_t i;
  volatile uint8_t *f;
  uint8_t ret;

  if (nprocs >= 4) {
    k_print("spawn: too many procs\r\n");
    return SPAWN_FAILED;
  }
  p = &plist[nprocs];

  // This needs to be done before allocating and loading the pages
  p->state     = PROC_STATE_WAITING;
  p->exit_code = 0;
  p->lba       = (uint8_t)lba;
  p->nblocks   = (uint8_t)nblocks;
  p->SP        = 0xFC;
  p->name[0]   = 0;

  // Allocate the pages
  ret = alloc_page(p);
  k_print("alloc_page: returned\n");
  if (ret) {
  	k_print("alloc_page: Returned FAILURE\n");
  	return SPAWN_FAILED;
  }

  // Write the stuff to the allocated pages
  ret = write_pages(p);
  k_print("write_page: returned\n");
  if (ret) {
 		k_print("write_page: Returned FAILURE\n");
  	return SPAWN_FAILED;
  }

  // This can only be done AFTER the pages have been alloced.
  //
  // Entry point: BBX header bytes 4-5, copied by write_pages to virtual $1004.
  // Virtual page 4 is the one it lives in, so read it through that page's frame.
  f = (volatile uint8_t*)(((uint16_t)p->mmu_ppn_table[4] << MMU_PAGE_SHIFT) | 0x0004);
  entry = f[0] | ((uint16_t)f[1] << 8);

  // Stack top for the program's cc65 stack: the top byte of its last page
  // (image + stack pages start at virtual page 4). Stored in header bytes 6-7
  // (virtual $1006); the program's crt0 loads sp from there. Written after
  // write_pages, which copies the file's header over these bytes.
  stack_top = ((uint16_t)(4 + prog_pages(p->nblocks)) << MMU_PAGE_SHIFT) - 1;
  f = (volatile uint8_t*)(((uint16_t)p->mmu_ppn_table[4] << MMU_PAGE_SHIFT) | 0x0006);
  f[0] = (uint8_t)stack_top;
  f[1] = (uint8_t)(stack_top >> 8);

  // RTI frame on the child's stack page (virtual page 0, holding $0100-$01FF).
  // SP+1/+2/+3 = status/PCL/PCH for the resume rti; SP = $FC.
  f = (volatile uint8_t*)(((uint16_t)p->mmu_ppn_table[0] << MMU_PAGE_SHIFT) | 0x01FD);
  f[0] = 0x20;                    // status (bit5 set, I clear)
  f[1] = (uint8_t)entry;          // PCL
  f[2] = (uint8_t)(entry >> 8);   // PCH

  nprocs++;
  return nprocs - 1;              // the slot just filled
}
