; NetLink ROM dumper: uploaded with AT** (S-record loader, bank3:653F), runs from ext RAM.
; Sends "NLDUMP1\n", the 16 x 8 KB ROM pages (131072 bytes), then the 16-bit byte sum (lo, hi)
; to the Saturn through the C39 host RX FIFO, then restarts the firmware through the reset vector.
; Only NMOS 6502 opcodes are used: the R65C19 reuses several 65C02 encodings (e.g. $64 = ADD zp),
; and its $B1 is "(zp),X" (pointer + X), so the "(ptr),y" below is written for ca65 but indexes by X.
        .setcpu "6502"

HFIFO   = $20           ; C39 16550A mode: write = byte to host (RX FIFO)
GPFS    = $2E           ; bit 0 = RX FIFO full (16450 and 16550A modes)
FSR     = $30           ; bit 1 = RX FIFO empty (RCEMT)
BANK3   = $1B           ; window 6000-7FFF; $70|n maps ROM page n (reset value $73)

ptr     = $F0           ; zero-page pointer into the window
page    = $F2
sum     = $F3           ; 16-bit byte sum
RESET   = $FFFE         ; R65C19: RES vector at $FFFE (BRK/NMI at $FFFC)

        .org $BC00
start:  sei
        cld
        ldx #0
hdr:    lda msg,x
        beq body
        jsr putc
        inx
        bne hdr
body:   lda #0
        sta sum
        sta sum+1
        sta page
pgloop: lda page
        ora #$70
        sta BANK3
        lda #$00
        sta ptr
        lda #$60
        sta ptr+1
        ldx #0          ; R65C19: opcode $B1 is (zp),X, not (zp),Y
byte:   lda (ptr),y     ; assembles to B1 = LDA (ptr),X here
        jsr putc
        clc
        adc sum
        sta sum
        bcc :+
        inc sum+1
:       inx
        bne byte
        inc ptr+1
        lda ptr+1
        cmp #$80
        bne byte
        inc page
        lda page
        cmp #16
        bne pgloop
        lda #$73        ; firmware's own mapping
        sta BANK3
        lda sum
        jsr putc
        lda sum+1
        jsr putc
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

msg:    .byte "NLDUMP1", $0A, 0
