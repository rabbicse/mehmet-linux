; Shared 16-bit routines: print to screen (BIOS) and COM1 serial (direct I/O)

print:                      ; DS:SI -> 0-terminated string
    lodsb
    test al, al
    jz .done
    mov ah, 0x0E
    mov bx, 0x0007
    int 0x10
    call serial_putc
    jmp print
.done:
    ret

serial_init:                ; COM1, 115200 8N1
    mov dx, 0x3F9
    xor al, al
    out dx, al
    mov dx, 0x3FB
    mov al, 0x80
    out dx, al
    mov dx, 0x3F8
    mov al, 1
    out dx, al
    mov dx, 0x3F9
    xor al, al
    out dx, al
    mov dx, 0x3FB
    mov al, 0x03
    out dx, al
    ret

serial_putc:                ; AL = char (works in 16- and 32-bit code)
    push ax
    mov dx, 0x3FD
.wait:
    in al, dx
    test al, 0x20
    jz .wait
    pop ax
    mov dx, 0x3F8
    out dx, al
    ret
