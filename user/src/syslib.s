; ==========================================================================
; syslib.s — user-side syscall stubs with standard C names (see syslib.h)
;
; Syscall ABI (see docs/syscalls.md):
;   arguments in the program's own zero page (the ABI block, see below),
;   then PHA/PHX/PHY, BRK, .byte <syscall number>.
;   The kernel returns to the instruction after the number byte; the
;   stub restores Y/X/A and reads the result from SYS_RET / SYS_A_REG.
;
; cc65 calling convention (__fastcall__ by default): the LAST argument comes
; in A/X, the earlier ones are on the C stack (take them with popax).
; ==========================================================================

.import popax

.export _putchar
.export _fputs
.export _puts
.export _getchar
.export _getchar_nb
.export _fgets
.export _exit
.export _sched_yield
.export _block_read
.export _block_write
.export _spawn

; These are STILL in program zp (user mode, not in real hardware zp).
; SYS_ABI_BASE / SYS_ABI_SIZE come from common.mk (ca65 -D); the offsets
; must match the OFF_* defines in os/kernel/src/syscalls.c.
SYS_RET       = SYS_ABI_BASE + $03
SYS_ARG0_LO   = SYS_ABI_BASE + $04
SYS_ARG0_HI   = SYS_ABI_BASE + $05
SYS_ARG1_LO   = SYS_ABI_BASE + $06
SYS_ARG1_HI   = SYS_ABI_BASE + $07
SYS_ARG2_LO   = SYS_ABI_BASE + $08
SYS_ARG2_HI   = SYS_ABI_BASE + $09
SYS_A_REG     = SYS_ABI_BASE + $10   ; for syscalls taking or returning a byte

; Build-time checks: every slot inside the block, block inside zero page
.assert SYS_A_REG < SYS_ABI_BASE + SYS_ABI_SIZE, error, "syslib.s: ABI slot outside SYS_ABI_SIZE, grow it in common.mk"
.assert SYS_ABI_BASE + SYS_ABI_SIZE <= $100, error, "syslib.s: syscall ABI block does not fit in zero page"

.segment "CODE"

; ------------------------------------------------------------
; int putchar(int c)          returns c
; ------------------------------------------------------------
_putchar:
    sta SYS_A_REG
    pha
    phx
    phy
    brk
    .byte 2
    ply
    plx
    pla
    lda SYS_A_REG
    ldx #0
    rts

; ------------------------------------------------------------
; int getchar(void)           waits for a key
; ------------------------------------------------------------
_getchar:
    pha
    phx
    phy
    brk
    .byte 3
    ply
    plx
    pla
    lda SYS_A_REG
    ldx #0
    rts

; ------------------------------------------------------------
; int getchar_nb(void)        the next key, or -1 (A/X = $FFFF) if none
; ------------------------------------------------------------
_getchar_nb:
    pha
    phx
    phy
    brk
    .byte 8
    ply
    plx
    pla
    lda SYS_RET
    bne @none
    lda SYS_A_REG
    ldx #0
    rts
@none:
    lda #$FF
    tax
    rts

; ------------------------------------------------------------
; int fputs(const char *s, void *stream)     no newline added
; cc65 passes stream in A/X (ignored), s is on the C stack
; ------------------------------------------------------------
_fputs:
    jsr popax                   ; A/X = s
    sta SYS_ARG0_LO
    stx SYS_ARG0_HI
    pha
    phx
    phy
    brk
    .byte 4
    ply
    plx
    pla
    lda #0
    tax
    rts

; ------------------------------------------------------------
; int puts(const char *s)     s, then a newline (sent as a second PUTC)
; cc65 passes s in A/X
; ------------------------------------------------------------
_puts:
    sta SYS_ARG0_LO
    stx SYS_ARG0_HI
    pha
    phx
    phy
    brk
    .byte 4
    ply
    plx
    pla
    lda #$0A
    sta SYS_A_REG
    pha
    phx
    phy
    brk
    .byte 2
    ply
    plx
    pla
    lda #0
    tax
    rts

; ------------------------------------------------------------
; char *fgets(char *s, int n, void *stream)
; Reads one line into s (at most n-1 chars plus the 0). Returns s, or NULL
; if the kernel refused the buffer. n above 255 is clamped to 255.
; cc65 stack: s is pushed first, then n; stream is in A/X (ignored).
; ------------------------------------------------------------
_fgets:
    jsr popax                   ; A/X = n
    cpx #0
    beq @n_ok
    lda #$FF                    ; n > 255: the kernel takes an 8-bit size
@n_ok:
    sta SYS_ARG1_LO
    jsr popax                   ; A/X = s
    sta SYS_ARG0_LO
    stx SYS_ARG0_HI
    pha
    phx
    phy
    brk
    .byte 12
    ply
    plx
    pla
    lda SYS_RET
    beq @ok
    lda #0                      ; refused: return NULL
    tax
    rts
@ok:
    lda SYS_ARG0_LO             ; return s
    ldx SYS_ARG0_HI
    rts

; ------------------------------------------------------------
; void exit(int status)       never returns
; ------------------------------------------------------------
_exit:
    sta SYS_A_REG
    pha
    phx
    phy
    brk
    .byte 1
    ; Should never return, so if we reach here, just hang
@hang:
    jmp @hang

; ------------------------------------------------------------
; void sched_yield(void)
; ------------------------------------------------------------
_sched_yield:
    brk
    .byte 0
    rts

; ------------------------------------------------------------
; uint8_t block_read(uint16_t lba, uint8_t *buf)
;
; cc65 __fastcall__ on entry:
;   A/X       buf (the last argument, lo/hi)
;   C stack   lba (2 bytes at (sp), taken off with popax)
; buf must not cross a 1 KB virtual page (the kernel translates only its
; start address).
; ------------------------------------------------------------
_block_read:
    sta SYS_ARG1_LO
    stx SYS_ARG1_HI

    jsr popax
    sta SYS_ARG0_LO
    stx SYS_ARG0_HI

    pha
    phx
    phy
    brk
    .byte 5
    ply
    plx
    pla

    lda SYS_RET
    ldx #0
    rts

; ------------------------------------------------------------
; uint8_t block_write(uint16_t lba, uint8_t *buf)
; ------------------------------------------------------------
_block_write:
    sta SYS_ARG1_LO
    stx SYS_ARG1_HI

    jsr popax
    sta SYS_ARG0_LO
    stx SYS_ARG0_HI

    pha
    phx
    phy
    brk
    .byte 6
    ply
    plx
    pla

    lda SYS_RET
    ldx #0
    rts

; ------------------------------------------------------------
; int spawn(uint16_t lba, uint8_t nblocks)
; Loads nblocks sectors from lba into a new process. Returns its slot
; number, or -1 (A/X = $FFFF) if the kernel refused (bad arguments, no
; free slot, or the program could not be loaded).
; cc65 stack: lba; nblocks is in A.
; ------------------------------------------------------------
_spawn:
    sta SYS_ARG1_LO             ; nblocks

    jsr popax
    sta SYS_ARG0_LO
    stx SYS_ARG0_HI

    pha
    phx
    phy

    brk
    .byte 7

    ply
    plx
    pla

    lda SYS_RET                 ; check the status first: on failure the
    bne @fail                   ; kernel does not write SYS_A_REG
    lda SYS_A_REG               ; slot number
    ldx #0
    rts
@fail:
    lda #$FF
    tax
    rts
