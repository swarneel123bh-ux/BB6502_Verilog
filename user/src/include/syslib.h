// ==========================================================================
// syslib.h — the user-side C library: syscall wrappers with standard C names
// (implemented in syslib.s). Nothing else is linked in: the programs use
// none.lib, so these are the only implementations of these names.
//
// Syscall numbers (the byte after BRK) must match the enum in
// os/kernel/src/syscalls.c.
// ==========================================================================
#ifndef SYSLIB_H
#define SYSLIB_H

#include <stdint.h>

#define SYS_YIELD        0
#define SYS_EXIT         1
#define SYS_PUTC         2
#define SYS_GETC         3
#define SYS_PUTS         4
#define SYS_BLOCK_READ   5
#define SYS_BLOCK_WRITE  6
#define SYS_SPAWN        7
#define SYS_GETC_NB      8
#define SYS_OPEN_FAT     9    // reserved
#define SYS_READ_FAT     10   // reserved
#define SYS_PROCESS_CREATE 11 // reserved
#define SYS_FGETS        12

// There is one console, so the stream arguments take no real value.
// Pass stdin / stdout as C programs do.
#ifndef NULL
#define NULL    ((void *)0)
#endif
#define stdin   ((void *)0)
#define stdout  ((void *)1)

int      putchar(int c);                          // prints c; returns c
int      fputs(const char *s, void *stream);      // prints s, no newline
int      puts(const char *s);                     // prints s and a newline
int      getchar(void);                           // waits for a key
int      getchar_nb(void);                        // next key, or -1 if none
char    *fgets(char *s, int n, void *stream);     // line input, see below
void     exit(int status);                        // ends the process
void     sched_yield(void);                       // lets other processes run
uint8_t  block_read(uint16_t lba, uint8_t *buf);  // 512 bytes; 0 = OK
uint8_t  block_write(uint16_t lba, uint8_t *buf); // 512 bytes; 0 = OK
int      spawn(uint16_t lba, uint8_t nblocks);    // new slot number, or -1

// fgets(s, n, stdin): reads one line into s, with at most n-1 characters
// plus the 0 terminator. The newline is kept, as in C. Backspace erases.
// Returns s, or NULL if the kernel refused the buffer (not writable, or n is 0).
// n larger than 255 is treated as 255 (the kernel takes an 8-bit size).

// spawn(lba, nblocks): loads nblocks 512-byte sectors from disk sector lba as
// a new process, which starts at its next turn; the caller keeps running.
// Returns the new process's slot number, or -1 if the kernel refused:
// nblocks is 0, lba is above 255, every slot is taken, or the program could
// not be loaded. nblocks must cover the whole program (wc -c, round up).

#endif
