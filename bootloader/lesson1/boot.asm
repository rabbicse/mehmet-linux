; =====================================================================
; Mehmet Linux - Lesson 1: a 512-byte BIOS boot sector
; ---------------------------------------------------------------------
; Power-on -> BIOS POST -> BIOS reads sector 0 of the boot disk into
; memory at 0x7C00, checks the last two bytes are 0x55 0xAA, and jumps
; there with the CPU in 16-bit "real mode". DL = boot drive number.
; =====================================================================
BITS 16
ORG 0x7C00

start:
    cli                     ; no interrupts while we set up the stack
    xor ax, ax
    mov ds, ax              ; data segment   = 0
    mov es, ax              ; extra segment  = 0
    mov ss, ax              ; stack segment  = 0
    mov sp, 0x7C00          ; stack grows DOWN from just below our code
    sti
    cld                     ; lodsb moves forwards through memory
    jmp 0x0000:main         ; some BIOSes jump to 07C0:0000 - force CS=0

main:
    call serial_init
    mov si, msg
    call print
.halt:
    cli
    hlt                     ; sleep the CPU forever
    jmp .halt

; ---- print the 0-terminated string at DS:SI to screen AND serial ----
print:
    lodsb                   ; AL = [SI], SI++
    test al, al
    jz .done
    mov ah, 0x0E            ; BIOS video service: teletype output
    mov bx, 0x0007          ; page 0, light-grey colour
    int 0x10                ; ask BIOS to draw the character
    call serial_putc        ; and send it to COM1 too
    jmp print
.done:
    ret

; ---- COM1 UART (16550) at I/O port 0x3F8: talk to hardware directly --
serial_init:
    mov dx, 0x3F9
    xor al, al
    out dx, al              ; disable UART interrupts
    mov dx, 0x3FB
    mov al, 0x80
    out dx, al              ; DLAB=1: next writes set the baud divisor
    mov dx, 0x3F8
    mov al, 1
    out dx, al              ; divisor 1 = 115200 baud
    mov dx, 0x3F9
    xor al, al
    out dx, al
    mov dx, 0x3FB
    mov al, 0x03
    out dx, al              ; 8 data bits, no parity, 1 stop bit
    ret

serial_putc:                ; AL = character
    push ax
    mov dx, 0x3FD           ; line status register
.wait:
    in al, dx
    test al, 0x20           ; transmitter empty?
    jz .wait
    pop ax
    mov dx, 0x3F8
    out dx, al
    ret

msg: db 'Hello from Mehmet Linux!', 13, 10
     db 'CPU started in 16-bit real mode at 0x7C00.', 13, 10, 0

times 510-($-$$) db 0       ; pad to 510 bytes
dw 0xAA55                   ; boot signature (bytes 55 AA)
