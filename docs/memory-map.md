# Memory map

## CPU address space (what code sees)

| Range | What |
|---|---|
| `$0000-$7FFF` | **RAM, through the MMU**: 32 virtual pages of 1 KB (`VA[14:10]` = page number). Identity-mapped in kernel mode. |
| `$8000-$80FF` | **I/O window** (see [hardware.md](hardware.md)). Never put code or data here. |
| `$8100-$FFF7` | Boot ROM (`os/boot/boot.s`; unused space is `$EA` = NOP) |
| `$FFF8-$FFF9` | `ret_user_mode` pointer (BB6502-specific; the kernel uses `JMP ($FFF8)`) |
| `$FFFA-$FFFB` | NMI vector → `nmi_handler` (`RTI`) |
| `$FFFC-$FFFD` | RESET vector → `reset` |
| `$FFFE-$FFFF` | IRQ/BRK vector → `brk_trampoline` (`JMP ($00FE)`) |

### I/O window

| Address | Register |
|---|---|
| `$8000` | ACIA data |
| `$8001` | ACIA status |
| `$8002` | GPU data |
| `$8003` | GPU status |
| `$8080-$809F` | MMU page table `ppn[0..31]` |
| `$80A0-$80A3` | MMU user-access bits (32 bits) |
| `$80A4-$80A7` | MMU write-permission bits (32 bits) |
| `$80A8` | MMU mode (bit 0: 1 = kernel, 0 = user) |
| `$80A9-$80BF` | MMU, reserved (read as 0) |
| `$80E0-$80E3` | Disk LBA (32-bit, little-endian) |
| `$80E4` | Disk command |
| `$80E5` | Disk status |
| `$80E6` | Disk data |
| `$80E7` | Disk buffer pointer reset |

Everything else in the window reads as `$FF` and ignores writes.

## Physical RAM (32 KB = 32 pages of 1 KB)

| Physical pages | Range | Used by |
|---|---|---|
| 0–7 | `$0000-$1FFF` | **Kernel**: zero page (`$00-$1F` cc65, `$30-$55` fixed slots, `$FE/$FF` BRK handler pointer), stack `$0100`, kernel code and data `$0200-` (the image is padded to `$1FFF`, 8 KB). |
| 8–27 | `$2000-$6FFF` | User programs. `alloc_page` (`page_alloc.c`) hands these out first-fit at spawn time; `exit` and a fault give them back. |
| 28–31 | `$7000-$7FFF` | **Kernel high page** (`KHIGH` in `kernel.cfg`): process table `plist` at `$7000`, disk buffer `block_buf` at `$7100`, and the kernel's cc65 C stack growing down from `$7EFF` |

Each process gets its own pages and sees only those (user and write bits per virtual page, restored on every switch). A process can't reach another process's pages, the kernel's, or the I/O window; trying it raises an NMI and the kernel kills the process.

## Inside a process (virtual addresses)

| Range | What |
|---|---|
| `$0000-$00FF` | Its own zero page: syscall ABI block at `$30-$40`, then cc65's variables from `$41` (both positions derived from `common.mk`, see [syscalls.md](syscalls.md#syscall-abi)) |
| `$0100-$01FF` | Its own hardware stack (starts at `SP=$FC` with an RTI frame built by `spawn_bbx`) |
| `$1000-$1007` | BBX header: `'BX'`, load address, entry point, stack top (the kernel writes the stack top at load time) |
| `$1008-` | Code, read-only data, data, BSS |
| just below the stack top | cc65 software stack, growing down from the top of the program's last page (512 bytes reserved, see `PROG_STACK_BYTES` in `page_alloc.h`) |

## Disk image (`build/disk.img`, 1.44 MB, 2880 sectors of 512 bytes)

The disk is first formatted **FAT32** by `mformat -F`: reserved sectors 0–31, FATs 32–75, data from LBA 76. The boot pieces are then written **raw** with `dd` at fixed sectors (numbers in `common.mk`):

| LBA | Contents |
|---|---|
| 0 | FAT32 boot sector (the kernel checks its `55 AA` signature) |
| 100 | Boot record ('BBBR', kernel LBA, sector count) |
| 101–107 | `kernel.bbx` (3584 bytes) |
| 200 | `hello.bbx` |
| 210 | `hello2.bbx` |
| 220 | `disktest.bbx` |

The raw sectors are inside the FAT data area but are not reserved in the FAT. If files are copied onto the disk (`disk/` directory → `mcopy`), they may land on the same sectors.
