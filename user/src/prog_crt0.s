; ==========================================================================
; prog_crt0.s — user program start-up and BBX header
;
; Programs are linked at virtual $1000 (prog.cfg). HDR emits the 8-byte BBX
; header; the kernel's spawn_bbx reads the entry point from it and writes the
; stack top (the last word) into it before the program runs.
; ==========================================================================
.setcpu "65C02"

.import _main
.import _sys_exit
.export __STARTUP__ : abs = 1
.include "zeropage.inc"

.segment "HDR"
        .byte $42, $58              ; 'B','X' magic
        .word $1000                 ; load address
        .word entry                 ; entry point
stack_top:
        .word $0000                 ; cc65 stack top: filled in by the kernel at load time

.segment "CODE"
entry:
        ldx #$ff
        txs                         ; init hw stack
        ; cc65 software stack: the top of this program's own pages (the kernel
        ; wrote it into the header, see spawn_bbx)
        lda stack_top
        sta sp
        lda stack_top+1
        sta sp+1
        cld
        jsr _main
        jmp _sys_exit
forever:
        bra forever                 ; trap (no return-to-kernel yet)
