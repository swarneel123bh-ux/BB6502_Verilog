/* Page allocator */
#include "include/fastmem.h"
#include "include/kernel.h"
#include "include/proc.h"
#include "include/block.h"
#include "include/page_alloc.h"
#include "include/devices.h"

static uint32_t kern_page_map = 0xF00000FF;	// Bitmap to show which pages are occupied (kernel: pages 0-7 and 28-31)
// bit0=page0, bit1=page1, etc

uint8_t prog_pages(uint8_t nblocks) {
	uint32_t bytes = (uint32_t)nblocks * 512 + PROG_STACK_BYTES;
	return (uint8_t)((bytes + 1023) / 1024);	// round up to whole 1 KB pages
}

uint8_t alloc_page(PROCESS *proc) {

	uint8_t nblocks = proc->nblocks;

	// One block is 512 bytes = 0.5 kB
	// One page is 1 kB
	// So two blocks can fit in a page
	uint16_t n_pages = prog_pages(nblocks) + 1;	// image + stack pages, plus virtual page 0 (zero page, hw stack)

	uint32_t mask = 0x00000100;	// Low bits correspond to low pages
	uint8_t mmu_ppn_idx = 0;	// how many physical pages we have handed out so far
	uint8_t vpage;			// the virtual page this physical page is mapped to
	uint8_t page_number = 8;		// Can only allocate page 8 onwards, and max upto page 27

	uint8_t i;

	// Start with nothing mapped: unused entries point at physical page 0 and
	// have no u/w bits, so any access to them faults (mem_blocked in tb.v)
	for (i = 0; i < MMU_NPAGES; i++) {
		proc->mmu_ppn_table[i] = 0;
	}
	proc->mmu_ubits = 0;
	proc->mmu_wbits = 0;

	while (n_pages && (page_number < 28)) {

		if (!(kern_page_map & mask)) {	 // Found a page, allocate, allow u and w access
			kern_page_map |= mask;
			// Map by virtual page, not by allocation order: the first page is the
			// stack (vpage 0), the rest are the program image from vpage 4 ($1000)
			vpage = (mmu_ppn_idx == 0) ? 0 : mmu_ppn_idx + 3;
			proc->mmu_ppn_table[vpage] = page_number;
			mmu_ppn_idx++;
			n_pages --;
			proc->mmu_ubits |= (uint32_t)1 << vpage;	// u/w bits are indexed by virtual page
			proc->mmu_wbits |= (uint32_t)1 << vpage;
		}

		page_number ++;
		mask <<= 1U;
	}

	if (n_pages) return FAILURE;
	return SUCCESS;
}

uint8_t free_pages(PROCESS *proc) {
	uint32_t mask;
	uint8_t page_number = 0;
	uint8_t i;

	// Clear the ubits and wbits
	proc->mmu_ubits = 0;
	proc->mmu_wbits = 0;

	for (i = 0; i < 32; i ++) {
		page_number = proc->mmu_ppn_table[i];
		if (page_number == 0) continue;
		mask = (uint32_t) 1 << page_number;

		if (!(kern_page_map & mask)) {	// Page isnt set but process claims it is
			// Something has gone very wrong, panic and die
			// kernel_panic();
			return FAILURE;
		}

		kern_page_map &= ~(mask);
	}

	return SUCCESS;
}


uint8_t write_pages(PROCESS *proc) {
	uint16_t b, entry, virt_addr, phys;

	if (block_read(proc->lba, block_buf)) {
    k_print("spawn: read fail\r\n");
    // k_err_buf_print("spawn: read fail");
    return FAILURE;
  }

  if (block_buf[0] != 0x42 || block_buf[1] != 0x58) {
    k_print("spawn: bad BBX magic\r\n");
    // k_err_buf_print("spawn: bad BBX magic");
    return FAILURE;
  }
  entry = block_buf[4] | (block_buf[5] << 8);

  // No translation in kernel mode: write the child's pages by physical address.
  for (b = 0; b < proc->nblocks; b++) {

    if (b != 0) {
      if (block_read(proc->lba + b, block_buf)) {
        k_print("spawn: read fail\r\n");
        // k_err_buf_print("spawn: read fail");
        return FAILURE;
      }
    }

    virt_addr = 0x1000 + (b << 9);

    // Translate through the new page table, if u and w bits are set
    // A 512-byte block never crosses a 1 KB page here
    // (virt_addr is 512-aligned), so one lookup is enough.
    phys = (
    	(uint16_t)proc->mmu_ppn_table[
     		virt_addr >> MMU_PAGE_SHIFT
       ] << MMU_PAGE_SHIFT
    ) | (virt_addr & MMU_PAGE_MASK);

    memcpy512((void*)phys, block_buf);
  }

  return SUCCESS;
}
