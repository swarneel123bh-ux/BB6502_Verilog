; ==========================================================================
; nmi.s — MMU fault handler entry (reached through nmi_trampoline in ROM,
; which jumps through $FC/$FD to _nmi_handler).
;
; The work is in C (nmi.c). This file only enters C and then switches to the
; next process, because C can't leave with RTI. Same exit as do_preempt,
; without saving the dead process.
; ==========================================================================
.setcpu "65C02"
.include "include/zp.s"

.import _handle_nmi
.import _schedule_process
.import calc_proc_ptr
.import restore_process
.export _nmi_handler

; Same values as in yield.s (PROCESS offsets and state)
PROC_OFF_STATE      = 0
PROC_STATE_RUNNING  = $02

_nmi_handler:
				jsr _handle_nmi			; kill the faulting process (C)

				jsr _schedule_process	; pick the next waiting process (updates plist_idx)
				jsr calc_proc_ptr		; ZP_CURR_PROC_PTR = &plist[plist_idx]

				ldy #PROC_OFF_STATE		; mark it RUNNING
				lda #PROC_STATE_RUNNING
				sta (ZP_CURR_PROC_PTR),y

				jmp restore_process
