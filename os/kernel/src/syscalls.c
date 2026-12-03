#include <stdint.h>
#include "include/block.h"
#include "include/kernel.h"
#include "include/devices.h"
#include "include/page_alloc.h"
#include "include/proc.h"

// ============================================================================
// Syscall dispatch. Runs in KERNEL MODE, where the MMU bypasses translation,
// so every address used here is PHYSICAL.
//
// Two distinct sources of data:
//   * Syscall NUMBER  -> placed in the KERNEL's zero page ($32) by brk.s
//                        (extracted from the inline byte after BRK). Read it
//                        straight from kernel ZP, no translation.
//   * Syscall ARGS    -> written by the user into the USER's zero page while
//                        still in user mode. The user's ABI slots ($33.. by
//                        default, SYS_ABI_BASE) live in the physical page
//                        behind the user's virtual page 0 = (MMU_PPN0 << 10)
//                        | offset. They are NOT visible at the kernel's own $33..
//
// Pointer payloads (e.g. the puts string) are USER VIRTUAL addresses. They are
// translated by the POINTER'S OWN page, i.e. MMU_PPN[(va>>10)&31],
// not blindly through PPN0.
// ============================================================================

// Number lives in kernel ZP (brk.s wrote it there). Plain value, no xlate.
#define SYS_NUM       (*(volatile uint8_t*)0x32)

// ABI slot addresses within the USER's zero page. SYS_ABI_BASE comes from
// common.mk (cc65 -D); the offsets must match user/src/syslib.s.
#ifndef SYS_ABI_BASE
#error "SYS_ABI_BASE not defined: build through the Makefile (common.mk)"
#endif
#define OFF_RET       (SYS_ABI_BASE + 0x03)
#define OFF_ARG0_LO   (SYS_ABI_BASE + 0x04)
#define OFF_ARG0_HI   (SYS_ABI_BASE + 0x05)
#define OFF_ARG1_LO   (SYS_ABI_BASE + 0x06)
#define OFF_ARG1_HI   (SYS_ABI_BASE + 0x07)
#define OFF_ARG2_LO   (SYS_ABI_BASE + 0x08)
#define OFF_ARG2_HI   (SYS_ABI_BASE + 0x09)
#define OFF_A_REG     (SYS_ABI_BASE + 0x10)   // byte in/out slot

// Error codes returned in SYS_RET ($33)
#define ENOSYS  0xFF
#define EFAULT  2     // buffer is not writable by this process
#define EINVAL  3     // bad argument (fgets: size 0; spawn: 0 blocks or LBA > 255)
#define EAGAIN  4     // spawn: no free slot, or the program could not be loaded

// Syscall numbers (must match user/src/include/syslib.h)
enum {
  SYS_YIELD          = 0,  // handled entirely in yield.s; never reaches here
  SYS_EXIT           = 1,  // marks the caller EXITED and switches to the next process
  SYS_PUTC           = 2,
  SYS_GETC           = 3,
  SYS_PUTS           = 4,
  SYS_BLOCK_READ     = 5,
  SYS_BLOCK_WRITE    = 6,
  SYS_SPAWN          = 7,  // load a program into a new slot (see do_spawn)
  SYS_GETC_NB        = 8,
  SYS_OPEN_FAT       = 9,  // reserved, not implemented (returns ENOSYS)
  SYS_READ_FAT       = 10, // reserved, not implemented (returns ENOSYS)
  SYS_PROCESS_CREATE = 11, // reserved, not implemented (returns ENOSYS)
  SYS_FGETS          = 12  // read one line into a user buffer (see do_fgets)
};

// ---- address-space helpers --------------------------------------------------
// MMU_PPN0 is the base of the 32 contiguous PPN registers ($8080..$809F), so
// MMU_PPN0[v] is the physical page mapped to the user's virtual page v
// (1 KB pages: v = VA[14:10]).
// These registers still hold the *user's* mapping while we are in the handler.

// Physical address of a slot in the user's zero page (always virtual page 0).
static volatile uint8_t* u_zp(uint8_t off) {
  return (volatile uint8_t*)(((uint16_t)*MMU_PPN0 << MMU_PAGE_SHIFT) | off);
}

// Translate an arbitrary user VIRTUAL address to its physical address, using
// the page register selected by the address's own top bits.
// NOTE: only the start is translated. A buffer that crosses a 1 KB virtual
// page boundary is NOT physically contiguous -- see do_block_* below.
static uint8_t* u_ptr(uint16_t va) {
  uint8_t page = MMU_PPN0[(va >> MMU_PAGE_SHIFT) & (MMU_NPAGES - 1)];
  return (uint8_t*)(((uint16_t)page << MMU_PAGE_SHIFT) | (va & MMU_PAGE_MASK));
}

// Assemble a 16-bit user pointer from two user-ZP arg slots.
static uint16_t u_arg(uint8_t off_lo, uint8_t off_hi) {
  return (uint16_t)(*u_zp(off_lo)) | ((uint16_t)(*u_zp(off_hi)) << 8);
}

// ---- syscalls ---------------------------------------------------------------

static void do_exit(void) {	// Exit syscall handler, all process jobs assumed done at this point
	plist[plist_idx].exit_code = *u_zp(OFF_A_REG);
	plist[plist_idx].state = PROC_STATE_EXITED;
		k_print("exited ");
		k_puthex(plist_idx);
		k_print(" code ");
		k_puthex(plist[plist_idx].exit_code);
		k_print("\n");
	free_pages(&plist[plist_idx]);	// This can be recorded as a job to be done when idle instead of doing it here
	return;
}

static void do_putc(void) {
  uint8_t c = *u_zp(OFF_A_REG);   // char passed by value in the user's A_REG slot
  k_putc(c);
  k_gputc(c);
  *u_zp(OFF_RET) = 0;
}

static void do_getc(void) {
  while (!(*ACIA_STATUS & 0x01));   // bit0 = RX has data
  *u_zp(OFF_A_REG) = *ACIA_DATA;
  *u_zp(OFF_RET)   = 0;
}

// Prints the user's string (no newline added; the user's puts() adds it).
// Each byte is translated on its own, so a string may cross a 1 KB page.
static void do_puts(void) {
  uint16_t va = u_arg(OFF_ARG0_LO, OFF_ARG0_HI);
  uint8_t c;
  while ((c = *u_ptr(va)) != 0) {
    k_putc(c);
    k_gputc(c);
    va++;
  }
  *u_zp(OFF_RET) = 0;
}

// True if the current process may write the user page holding virtual address va.
static uint8_t u_writable(uint16_t va) {
  uint8_t  vpage = (va >> MMU_PAGE_SHIFT) & (MMU_NPAGES - 1);
  uint32_t bit   = (uint32_t)1 << vpage;
  return (plist[plist_idx].mmu_ubits & bit) && (plist[plist_idx].mmu_wbits & bit);
}

// fgets(buf, n, stream): read one line from the console into the user buffer.
//   ARG0      = buffer (user virtual address)
//   ARG1 (lo) = buffer size n, 1..255 (the user stub clamps larger sizes)
// The line ends at CR or LF. As in C, the newline is kept in the buffer, and
// the buffer is always 0-terminated, so at most n-1 characters are stored.
// Backspace and DEL erase the last character, on the screen too.
// Typed characters are echoed on the ACIA and the GPU.
// Every byte is translated and permission-checked on its own, so a line may
// cross a 1 KB page. Returns EFAULT if a byte lands on a page the process
// cannot write (bytes before it are already stored).
//
// Note: waiting for a key here busy-waits with IRQs masked (as do_getc does),
// so other processes do not run until the line is complete.
static void do_fgets(void) {
  uint16_t va  = u_arg(OFF_ARG0_LO, OFF_ARG0_HI);
  uint8_t  max = *u_zp(OFF_ARG1_LO);
  uint8_t  len = 0;
  uint8_t  c;

  if (max == 0) {
    *u_zp(OFF_RET) = EINVAL;
    return;
  }

  while (len + 1 < max) {                  // keep one byte for the 0 terminator
    while (!(*ACIA_STATUS & 0x01));        // wait for a key (bit0 = RX has data)
    c = *ACIA_DATA;
    if (c == '\r') c = '\n';

    if (c == '\b' || c == 0x7F) {          // erase the last character
      if (len > 0) {
        len--;
        k_putc('\b'); k_putc(' '); k_putc('\b');
        k_gputc('\b'); k_gputc(' '); k_gputc('\b');
      }
      continue;
    }

    if (!u_writable(va + len)) {
      *u_zp(OFF_RET) = EFAULT;
      return;
    }
    *(u_ptr(va + len)) = c;
    k_putc(c);
    k_gputc(c);
    len++;
    if (c == '\n') break;
  }

  if (!u_writable(va + len)) {
    *u_zp(OFF_RET) = EFAULT;
    return;
  }
  *(u_ptr(va + len)) = 0;
  *u_zp(OFF_RET) = 0;
}

static void do_block_read(void) {
  uint32_t lba = u_arg(OFF_ARG0_LO, OFF_ARG0_HI);
  uint8_t* buf = u_ptr(u_arg(OFF_ARG1_LO, OFF_ARG1_HI));
  // WARNING: buf must not cross a 1 KB virtual-page boundary, or the tail of
  // the 512-byte transfer lands in the wrong physical page. Enforce alignment
  // in the user ABI, or make block_read translate per-page.
  *u_zp(OFF_RET) = block_read(lba, buf);
}

static void do_block_write(void) {
  uint32_t lba = u_arg(OFF_ARG0_LO, OFF_ARG0_HI);
  uint8_t* buf = u_ptr(u_arg(OFF_ARG1_LO, OFF_ARG1_HI));
  // Same page-crossing caveat as do_block_read.
  *u_zp(OFF_RET) = block_write(lba, buf);
}

static void do_getc_nb(void) {
  if (*ACIA_STATUS & 0x01) {
    *u_zp(OFF_A_REG) = *ACIA_DATA;
    *u_zp(OFF_RET)   = 0;
  } else {
    *u_zp(OFF_A_REG) = 0;
    *u_zp(OFF_RET)   = 1;            // 1 = no data available
  }
}

// spawn(lba, nblocks): load a program into a new process slot.
//   ARG0      = disk sector (LBA) of the BBX image
//   ARG1 (lo) = number of 512-byte sectors to load
// On success: A_REG = the new slot, RET = 0. The new process is WAITING and
// starts at its next turn; the caller returns from the syscall as usual.
// On failure A_REG is left alone and RET is EINVAL (0 sectors, or an LBA that
// doesn't fit PROCESS.lba, which is one byte) or EAGAIN (spawn_bbx failed).
static void do_spawn(void) {
  uint16_t lba = u_arg(OFF_ARG0_LO, OFF_ARG0_HI);
  uint8_t nblocks = *u_zp(OFF_ARG1_LO);
  uint8_t slot;

  if (nblocks == 0 || lba > 0xFF) {
    *u_zp(OFF_RET) = EINVAL;
    return;
  }

  slot = spawn_bbx(lba, nblocks);
  if (slot == SPAWN_FAILED) {
    *u_zp(OFF_RET) = EAGAIN;
    return;
  }
  *u_zp(OFF_A_REG) = slot;
  *u_zp(OFF_RET)   = 0;
}

static void do_enosys(void) {
  *u_zp(OFF_RET) = ENOSYS;
}

void syscall_dispatch(void) {
  switch (SYS_NUM) {
    case SYS_EXIT:         do_exit();        break;
    case SYS_PUTC:         do_putc();        break;
    case SYS_GETC:         do_getc();        break;
    case SYS_PUTS:         do_puts();        break;
    case SYS_BLOCK_READ:   do_block_read();  break;
    case SYS_BLOCK_WRITE:  do_block_write(); break;
    case SYS_GETC_NB:      do_getc_nb();     break;
    case SYS_FGETS:        do_fgets();       break;
    case SYS_SPAWN:        do_spawn();       break;
    case SYS_OPEN_FAT:
    case SYS_READ_FAT:     do_enosys();      break;
    default:               *u_zp(OFF_RET) = ENOSYS; break;
  }
}
