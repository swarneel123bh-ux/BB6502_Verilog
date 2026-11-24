# Build system

## Makefiles

| File | Builds |
|---|---|
| `Makefile` | Entry point: `all`, `run`, `debug`, `run-dbg`, `clean`, and the disk image |
| `common.mk` | Shared settings: tool names, flags, disk LBAs, output file names. Included by every makefile. |
| `rtl/rtl.mk` | `sim` → `build/sim/obj/Vtb`, `gpu` → `build/gpu`, `dbg` → `build/dbgsim/obj/Vtb` (all Verilator) |
| `os/kernel/kernel.mk` | Kernel → `build/kernel.bbx`, boot ROM → `build/bootrom.bin/.hex`, boot record → `build/bootrec.bin` |
| `user/prog.mk` | User programs → `build/hello.bbx`, `build/hello2.bbx`, `build/disktest.bbx` |

Everything goes to `build/`, which is git-ignored.

## Pipeline

```
os/kernel/src/*.c ─cc65─► build/*.s ─ca65─► build/*.o ┐
os/kernel/src/*.s ─────────────────ca65─► build/*.o ──┴─ld65 kernel.cfg─► kernel.bbx (+ kernel.map, kernel.dbg)
os/boot/boot.s ────────────────────ca65─► boot.o ─────ld65 boot.cfg─► bootrom.bin ─hexdump─► bootrom.hex
kernel.bbx size ─mkbootrec.py─► bootrec.bin
user/src/*.c,*.s ─cc65/ca65─► prog_*.o ─ld65 prog.cfg─► hello.bbx, hello2.bbx, disktest.bbx (+ .dbg)

dd 1.44 MB zeros ─mformat -F─► FAT32 ─mcopy disk/*─► ─dd bootrec @100, kernel @101, hello @200, hello2 @210, disktest @220, regtest @230─► disk.img

rtl/verilog-65C02-microcode/generic/*.v + rtl/tb.v + rtl/mmu6502.v ─verilator─► build/sim/obj/Vtb   (tools/fastsim/main.cpp, paced)
                                              same ─verilator --public-flat-rw─► build/dbgsim/obj/Vtb   (rtl/dbg/dbg_main.cpp + debugger.o)
rtl/dbg/debugger.c ─cc─► build/dbg/debugger.o (-lncurses)
tools/gpu.c ─cc (SDL2, SDL2_ttf)─► gpu
```

## Flags

- `cc65 -Oir --cpu 65c02 -g`: optimize, inline, register variables; 65C02 instructions; debug info.
- `ca65 --cpu 65c02 -g`
- `-g` and `ld65 --dbgfile` only produce the `build/*.dbg` symbol files the debugger loads. **The binaries are byte-identical with or without them.**
- Linking uses `none.lib` (cc65's runtime with no target system).
- `SYS_ABI_BASE` / `SYS_ABI_SIZE` (`common.mk`) define the syscall ABI block in every process's zero page. The same two numbers reach every tool:
  - cc65: `-DSYS_ABI_BASE=…`, for the kernel's `syscalls.c`
  - ca65: `-D SYS_ABI_BASE=…`, for `syslib.s`
  - ld65: `-D __SYS_ABI_BASE__=…` (`LD65_PROG_FLAGS`), for `prog.cfg`

  Override them for one build with `make SYS_ABI_BASE=128`, or change them in `common.mk`; then `make clean`. Builds stop with an error if the block, or cc65's zero page after it, no longer fits below `$100`.

## Linker configs

| Config | Places |
|---|---|
| `os/boot/boot.cfg` | ROM from `$8100` (NOP-filled) and vectors at `$FFF8-$FFFF` |
| `os/kernel/kernel.cfg` | Zero page `$00-$1F`, BBX header at `$0200`, code and data at `$0206-$0FFF` (filled, so `kernel.bbx` is always 3584 bytes). Kernel-only BSS (process table, disk buffer) lives in `KHIGH` at `$7000-$7CFF`, which is not part of the image. |
| `user/prog.cfg` | Syscall ABI block (position and size from `common.mk`), cc65 zero page right after it up to `$FF`, header at `$1000` (8 bytes), program from `$1008` |

## Disk LBAs

Set in `common.mk`:

| Variable | Value |
|---|---|
| `BOOT_REC_LBA` | 100 |
| `KERNEL_LBA` | 101 |
| `PROG_LBA` | 200 |
| `PROG2_LBA` | 210 |
| `PROG3_LBA` | 220 (`disktest`) |

The boot ROM hardcodes LBA 100 (`BOOT_REC_LBA` in `boot.s`). The program LBAs are also hardcoded in `os/kernel/src/main.c`. Keep all three in sync.

## Gotchas

- Object rules don't depend on `common.mk`. After changing a flag, run `make clean`.
- The simulator must be started from the project root: `tb.v` and `microcode.v` open files by relative path. The Makefile does this.
- `make run`, `make run-dbg` and `make gpu` create the FIFO `/tmp/bb6502_gpu` if it doesn't exist. They also recreate `/tmp/bb6502_in` as an empty **regular file** every time; a FIFO there would freeze the simulation, see [hardware.md](hardware.md#acia-serial-port).
- The whole build takes under a second. The read multiplexer in `tb.v` reads RAM, ROM and the disk buffer through continuous assignments (`ram_q`, `rom_q`, `dbuf_q`), and `mmu6502.v` does the same for its page table (`ppn_rd`). Keep that style: it keeps the Verilator build fast.
- `kernel.cfg` declares a `VECTORS` segment that nothing defines; ld65 warns and it's harmless.
