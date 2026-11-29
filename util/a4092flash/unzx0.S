; unzx0.S - C entry point for the salvador ZX0 depacker used in the ROM
;
; void *zx0_unpack_68k(const void *src, void *dst, const void **src_end)
;
; Unpacks the ZX0 stream at src into dst. Returns the end of the output
; and stores the end of the input in *src_end, so the caller can check
; both against the sizes in the zx0wrap header.

        section code,code

        public  _zx0_unpack_68k
_zx0_unpack_68k
        move.l  4(sp),a0
        move.l  8(sp),a1
        bsr     zx0_decompress
        move.l  a1,d0           ; end of output
        move.l  12(sp),a1
        move.l  a0,(a1)         ; end of input
        rts

        INCLUDE "unzx0_68000.S"
