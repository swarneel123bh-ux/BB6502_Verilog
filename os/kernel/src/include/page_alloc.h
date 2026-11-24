#ifndef PAGE_ALLOC_H
#define PAGE_ALLOC_H

#include "proc.h"

#define SUCCESS 0
#define FAILURE 1

#define ERR_NOPAGES 0	// Not enough free pages remaining

// Room reserved for a program's cc65 stack at the top of its own pages.
// Must match what the program's code expects (it just uses the stack top).
#define PROG_STACK_BYTES 512

/*
 * How many 1 KB pages a program needs for its image (nblocks x 512 bytes)
 * plus its stack, counted from virtual page 4 ($1000).
 */
uint8_t prog_pages(uint8_t nblocks);


/*
 * Allocates the required number of pages and fills the ppn table
 * returns SUCCESS on success, or FAILRE on failure and
 * writes to kern_err_buf (not implemented yet) the reason of failure
 */
uint8_t alloc_page(PROCESS *proc);

/*
 * Only called when program needs to exit
 * Deallocate the pages by setting the bits
 * on page_map to 0
 */
uint8_t free_pages(PROCESS *proc);

/*
 * Load the program's pages from disk to memory
 * MUST be called only after alloc_pages, otherwise may over
 * write wrong pages
 */
uint8_t write_pages(PROCESS *proc);

#endif
