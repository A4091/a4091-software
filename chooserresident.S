        INCLUDE "exec/resident.i"
        INCLUDE "exec/nodes.i"
        INCLUDE "lvo/exec_lib.i"

        XDEF    _boot_chooser_resident
_boot_chooser_resident:
        dc.w    RTC_MATCHWORD
        dc.l    _boot_chooser_resident,chooser_end
        dc.b    RTF_COLDSTART,1,NT_UNKNOWN,-45
        dc.l    chooser_name,chooser_name,chooser_init
chooser_name:
        dc.b    "scsi.bootmenu",0
        even

; Same entry in the Kickstart wrapper and the stock ROM's RAM chain.
; OpenResource returns the v1 resource whose first field after the Exec
; node is the winning driver's C callback. No board is required here.
chooser_init:
        lea     chooser_name(pc),a1
        jsr     _LVOOpenResource(a6)
        tst.l   d0
        beq.s   chooser_done
        move.l  d0,a0
        move.l  LN_SIZE(a0),d1
        beq.s   chooser_done
        move.l  d1,a0
        move.l  d0,-(sp)
        jsr     (a0)
        addq.l  #4,sp
chooser_done:
        moveq   #0,d0
        rts
chooser_end:
