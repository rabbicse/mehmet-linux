BITS 16                     ; the CPU starts in old 16-bit mode
ORG 0x7C00                  ; the BIOS loads us at this address

start:
    xor ax, ax
    mov ds, ax              ; data segment = 0
    mov ss, ax
    mov sp, 0x7C00          ; the stack grows down, below our code
    cld
    mov si, message         ; SI points to the text

print:
    lodsb                   ; AL = next letter, SI moves forward
    test al, al
    jz done                 ; a 0 byte ends the text
    mov ah, 0x0E            ; BIOS function: print one letter
    mov bx, 7
    int 0x10                ; call the BIOS
    jmp print

done:
    hlt                     ; sleep
    jmp done                ; if something wakes us, sleep again

message: db "Hello, This is Mehmet-OS in this vs code runner we can see a file name bootloader and in this folder there is a file name boot.asm that runs assembly!", 13, 10, 0

times 510-($-$$) db 0       ; fill with zeros up to byte 510
dw 0xAA55                   ; the last two bytes: 55 AA