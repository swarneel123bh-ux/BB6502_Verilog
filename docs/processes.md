# Processes and cooperative multitasking

Source: `os/kernel/src/proc.c`, `yield.s`, `include/proc.h`.

## Process table

`PROCESS plist[4]`, 64 bytes per entry, in the kernel's high page at `$7000`:

| Offset | Field |
|---|---|
| 0 | `state`: 0 exited, 1 waiting, 2 running |
| 1 | `exit_code` |
| 2 | `lba`: where it was loaded from |
| 3 | `nblocks` |
| 4–12 | `name[9]` (unused so far) |
| 13 | `SP`: saved hardware stack pointer |
| 14–45 | `mmu_ppn_table[32]`: saved page table (one entry per 1 KB virtual page) |
| 46–63 | Padding |

`yield.s` uses the offsets 0, 13 and 14 directly, and indexes the table with `plist_idx << 6`. If you change the struct, change both. `proc.h` has a compile-time check that the size stays 64 bytes.

## Loading: `spawn_bbx(lba, nblocks, base)`

1. Builds the page table. `base` names a 4 KB block of RAM, as before 1 KB pages, so virtual 1 KB page i gets the matching quarter of block `(base + (i >> 2)) & 7`: `ppn[i] = (((base + (i >> 2)) & 7) << 2) | (i & 3)`.
2. Reads sector `lba` and checks the `BX` magic. Takes the entry point from header bytes 4–5.
3. Copies `nblocks` sectors to virtual `$1000 + 512·b`. It does this by **physical** address, `(ppn[va >> 10] << 10) | (va & $3FF)`, because the kernel runs untranslated.
4. Builds an RTI frame on the new process's stack page (physical `(ppn[0] << 10) + $01FD`): status `$20` (I clear), then PCL and PCH of the entry point. It sets `SP = $FC`.
5. Marks the process `WAITING`.

## Starting: `sched_start()`

Selects `plist[0]` and sets all 32 `u_bits` and `w_bits` (4 bytes of `$FF` each). It loads that process's SP and page table, then `JMP ($FFF8)`. `ret_user_mode` switches to user mode and does `RTI`, which pops the frame `spawn_bbx` built, so the process starts at its entry point.

## Switching: `sched_yield()` → `do_yield`

```
process A: PHA PHX PHY ; BRK #0           (A/X/Y + RTI frame now on A's stack)
kernel:    brk_handler sees syscall 0 → do_yield
           plist[A]: state = WAITING, SP = S, ppn[0..31] = MMU page table
           schedule_process()              next WAITING after plist_idx, round robin
           plist[B]: state = RUNNING, S = SP, MMU page table = ppn[0..31]
           JMP ($FFF8) → user mode → RTI   (pops B's frame from *B's* stack page)
process B: PLY PLX PLA ; RTS              (back in B's sched_yield stub)
```

Only SP and the page table are saved in the table. Everything else (A, X, Y, flags, PC) lives on the process's own stack page, which is mapped back in when the page table is restored.

Processes switch in two ways:

- **Cooperative:** `sched_yield` switches in `do_yield`. A process that never yields only gives up the CPU when it is preempted.
- **Preemptive:** timer 0 ([timers.md](timers.md)) is the preemption tick. Its interrupt runs `do_preempt`, which saves the running process the same way `do_yield` does, then picks the next `WAITING` process and restores it. The interrupted instruction resumes exactly where it stopped, because the interrupt frame stays on that process's stack.

Every switch saves SP, the page table, and A, X and Y (offsets 46–48). The restore loads A, X and Y from the block before `RET_USER_MODE`, so a process sees its registers unchanged across a switch. The register test (below) checks that.

The timers 1–3 interrupts return to the same process without a switch. `irq_path` counts them and clears their flags, then returns through a fast path that does not save or restore the process.

Measured in simulation (1 clock = 1 µs; from `_brk_handler` entry to the RTI that resumes a process):

| Path | Clocks |
|---|---|
| Timer 1–3 fast return | about 140 (135–151) |
| Timer 0 preempt | about 1,900 (1,902–1,918) |
| `sched_yield` | about 1,880 (1,881–1,888) |

The preempt and yield cost is almost all the page-table save and restore. Syscalls that print are much slower, because `puts` waits for the ACIA between characters.

## Limitations

- At most 4 processes. `spawn_bbx` refuses more.
- `exit()` ends the process: its pages are freed and the slot is marked EXITED.
- No isolation. `base + k` wraps around, and every user page is accessible and writable (see [memory-map.md](memory-map.md#physical-ram-32-kb--32-pages-of-1-kb)). `main.c` gives regtest blocks 3–5 and disktest block 5, so the two overlap in physical RAM. They run correctly today, but this is luck, not isolation. Moving disktest to block 6 hung the boot: its buffer sits at virtual `$118A`, which maps to physical block 7, where the kernel keeps its process table and disk buffer. The 512-byte disk read overwrote the process table. Only the page allocator can fix this, by mapping each process only onto frames it owns.
- The kernel decides what to load in `main.c`, by fixed sector number. There is no shell and no loading by file name yet.

## Register test

`user/src/regtest.c` checks that A, X and Y survive a switch. It is on the disk at LBA 230 (`regtest.bbx`), but `main.c` spawns it in place of `hello2`. To go back to `hello2`, swap the two spawn lines (see the comment in `main.c`).

Each round loads A=`$A5`, X=`$5A`, Y=`$3C`, then either calls `sched_yield` (yield rounds) or runs a delay loop (preempt rounds, which timer 0 can interrupt). The registers are stored straight after, and any mismatch is counted. It prints a line every 100 rounds:

```
regtest: rounds=300 yield=150 preempt=150 fail_yield=0 fail_preempt=0
```

It is built without `-Oir`. With that flag, cc65 drops the register loads that come before the `jsr` in the yield round's inline asm, and the test would check nothing.
