; NetLink "did the program run" test: uploaded with AT** like payload.s, runs from ext RAM at $BC00.
; Sends the 4 bytes DE AD BE EF to the Saturn through the C39 host RX FIFO, waits until the
; Saturn has read them, then restarts the firmware through the reset vector.
; Only NMOS 6502 opcodes, all of them also used by payload.s.
        .setcpu "6502"

HFIFO   = $20           ; C39 16550A mode: write = byte to host (RX FIFO)
GPFS    = $2E           ; bit 0 = RX FIFO full
FSR     = $30           ; bit 1 = RX FIFO empty (RCEMT)
RESET   = $FFFE         ; R65C19: RES vector

        .org $BC00
start:  sei
        cld
        ldx #0
send:   lda dword,x     ; same loop as the header in payload.s: only opcodes it already uses
        beq drain
        jsr putc
        inx
        bne send
drain:  lda FSR         ; wait until the Saturn has read everything
        and #$02
        beq drain
        jmp (RESET)

putc:   pha
wfull:  lda GPFS
        and #$01
        bne wfull
        pla
        sta HFIFO
        rts

dword:  .byte $DE, $AD, $BE, $EF, 0   ; no zero byte inside: 0 ends the loop
