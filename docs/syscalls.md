# Syscalls, BBX executables and the boot record

## Syscall ABI

A program calls the kernel by putting arguments in **its own zero page** and executing `BRK`, followed by one byte holding the syscall number. The user-side stubs are in `user/src/syslib.s`. The C names are declared in `user/src/include/syslib.h`. There is no C library behind them: programs link with `none.lib`, so these stubs are the only `puts`, `exit`, etc.:

```asm
_puts:
    sta SYS_ARG0_LO      ; $34 by default: string pointer (cc65 passes it in A/X)
    stx SYS_ARG0_HI      ; $35
    pha                  ; save A/X/Y on the process stack:
    phx                  ; brk_handler can't, because the stack it sees
    phy                  ; belongs to the user
    brk
    .byte 4              ; syscall number
    ply                  ; execution resumes here after the kernel's RTI
    plx
    pla
    rts
```

### The ABI block

The slots live in a block in the program's zero page. Its position and size are set **once**, in `common.mk`: `SYS_ABI_BASE` (default 48 = `$30`) and `SYS_ABI_SIZE` (default 17, so `$30-$40`). Every tool gets those numbers from the Makefile:

| Who | Gets it as | Uses it for |
|---|---|---|
| `syslib.s` (user stubs) | `ca65 -D SYS_ABI_BASE=…` | `SYS_RET = SYS_ABI_BASE + 3`, … |
| `syscalls.c` (kernel) | `cc65 -DSYS_ABI_BASE=…` | `OFF_RET (SYS_ABI_BASE + 3)`, … |
| `prog.cfg` (linker) | `ld65 -D __SYS_ABI_BASE__=…` | Puts cc65's own zero-page variables right **after** the block, so they can never overlap it |

Slots, as offsets from `SYS_ABI_BASE`:

| Offset | Default address | Name | Use |
|---|---|---|---|
| +3 | `$33` | `SYS_RET` | Return code |
| +4/+5 | `$34/$35` | `ARG0` | First argument (lo/hi) |
| +6/+7 | `$36/$37` | `ARG1` | Second argument |
| +8/+9 | `$38/$39` | `ARG2` | Third argument |
| +$10 | `$40` | `SYS_A_REG` | Byte argument in / byte result out |

Offsets +0..+2 and +$0A..+$0F are currently unused on the user side.

**Adding a slot:**
1. Add it in `syslib.s` and with the same offset in `syscalls.c`.
2. If the block got longer, raise `SYS_ABI_SIZE`.
3. Run `make clean`.

The build checks itself:
- `syslib.s` asserts that `SYS_A_REG` lies inside the block and that the block fits in zero page.
- ld65 reports "overflows memory area 'ZP'" if cc65's variables no longer fit between the block and `$FF`.

Kernel side:
1. `BRK` vectors through `$FFFE` → `brk_trampoline` → `brk_handler` (`os/kernel/src/brk.s`), already in kernel mode.
2. The handler finds the user's stack through `MMU_PPN0`, checks the B flag (BRK versus IRQ), and fetches the number byte (translating the user's PC to a physical address through the page table).
3. It stores the number in the kernel's `$32`. Syscall 0 goes to `do_yield`; anything else goes to `syscall_dispatch()` (`syscalls.c`).
4. Syscall code reads its arguments from the *user's* zero page through `u_zp()`. User pointers are translated with `u_ptr()`, using the page of the pointer's own address.
5. Return: `JMP ($FFF8)` → `ret_user_mode` → user mode → `RTI` to the instruction after the number byte.

## Syscall list

Addresses below are the defaults (`SYS_ABI_BASE` = `$30`).

| # | Name | Arguments | Result |
|---|---|---|---|
| 0 | `sched_yield()` | — | Switches to the next waiting process (see [processes.md](processes.md)) |
| 1 | `exit(status)` | `$40` = status | Marks the caller EXITED, frees its pages and switches to the next process |
| 2 | `putchar(c)` | `$40` = char | Printed on ACIA + GPU (`\n` goes out as CR LF on the ACIA) |
| 3 | `getchar()` | — | Waits for a key; returns it in `$40` / A |
| 4 | `fputs(s, stream)` | `ARG0` = string | Printed on ACIA + GPU, no newline. The user `puts()` makes this call and then a PUTC of `\n` |
| 5 | `block_read(lba, buf)` | `ARG0` = LBA, `ARG1` = buffer | `$33` = 0 OK / 1 error |
| 6 | `block_write(lba, buf)` | `ARG0` = LBA, `ARG1` = buffer | `$33` = 0 OK / 1 error |
| 7 | `spawn(lba, nblocks)` | `ARG0` = LBA, `ARG1` lo = sectors | Loads the program into a new process slot; the caller keeps running. `$33` = 0 and `$40` = the new slot, or `$33` = 3 `EINVAL` (0 sectors, or LBA above 255) / 4 `EAGAIN` (no free slot, or the program could not be loaded). The user stub returns the slot, or -1 |
| 8 | `getchar_nb()` | — | `$40` = key and `$33` = 0, or `$33` = 1 if no key (the user stub returns -1) |
| 12 | `fgets(s, n, stream)` | `ARG0` = buffer, `ARG1` lo = n (1–255) | Reads one line into the buffer (newline kept, 0-terminated), echoed on ACIA + GPU. Backspace erases. `$33` = 0 OK, 2 `EFAULT` (buffer not writable), 3 `EINVAL` (n = 0). See below |
| 9–11 | `OPEN_FAT`, `READ_FAT`, `PROCESS_CREATE` | — | Reserved: `ENOSYS` |

### Line input: fgets

`fgets(s, n, stdin)` does what C does: it reads one line, keeps the newline and ends the string with 0. It is a kernel call, so the line editing (echo, backspace) is done once, in `do_fgets` (`os/kernel/src/syscalls.c`), not in every program. A line that is longer than n-1 comes back in pieces. Note that waiting for a key busy-waits with IRQs masked, so other processes wait until the line is complete (the same as `getchar`: a known limitation to fix before the shell waits for input).

`stdin` and `stdout` are placeholder pointers. There is one console, so the stream argument is ignored.

Passing arguments from C: cc65's default `__fastcall__` convention puts the **last** argument in A/X and pushes the earlier ones onto cc65's software stack. The callee must remove them. So `block_read(lba, buf)` stores A/X as `buf`, then calls `popax` to take `lba` off the stack. `user/src/disktest.c` tests this end to end: it reads sector 0 and checks for the `55 AA` signature.

Known problems:
- **A program must fit in the sectors it is spawned with.** `spawn_bbx` loads `nblocks` 512-byte sectors and does not check the size. `hello`, `hello2`, `disktest` and `test_fgets` are over 512 bytes, so they are spawned with 2 sectors. `test_string` (it links `string.c`) needs 4. A bigger program loaded with too few sectors runs as a truncated image and faults.
- **Block buffers can't cross pages.** A block buffer must not cross a 1 KB virtual page, because only the start address is translated. Align 512-byte buffers to 512 bytes to be safe.

## BBX executable format

Both the kernel and user programs are `.bbx` files: a header followed by the raw image. The kernel's header is 6 bytes. User programs have 8 bytes: `'BX'`, load address, entry point, and a stack top that the kernel fills in when it loads the program. Each program's `crt0` file emits the header in an `HDR` segment that the linker config places first.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Magic `'B' 'X'` (`$42 $58`) |
| 2 | 2 | Load address (little-endian): `$0200` for the kernel, `$1000` for programs |
| 4 | 2 | Entry point (little-endian) |
| 6 | … | Code and data, linked to run at load address + 6 |

## Boot record (LBA 100)

Written by `tools/mkbootrec.py` and read by the boot ROM:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Magic `'BBBR'` |
| 4 | 4 | Kernel LBA (little-endian) |
| 8 | 2 | Kernel size in sectors (little-endian) |
| 10 | 502 | Zero padding |
