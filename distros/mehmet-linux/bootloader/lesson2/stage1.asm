; =====================================================================
; Mehmet Linux - Lesson 2, stage 1 (boot sector, 512 bytes)
; Job: load stage 2 from the disk sectors right after us, then jump.
; A boot sector is too small for real work, so every bootloader
; (GRUB included) is split into a tiny stage 1 and a larger stage 2.
; =====================================================================
BITS 16
ORG 0x7C00

STAGE2_ADDR    equ 0x7E00   ; load stage 2 right after the boot sector
STAGE2_SECTORS equ 8        ; 8 x 512 = 4 KiB (must match stage2.asm)

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti
    cld
    jmp 0x0000:main

main:
    mov [boot_drive], dl    ; BIOS tells us which disk we booted from
    call serial_init
    mov si, msg_stage1
    call print

    mov di, 3               ; disks can fail transiently: try 3 times
.read:
    mov ah, 0x02            ; BIOS disk service: read sectors (CHS)
    mov al, STAGE2_SECTORS  ; how many sectors
    mov ch, 0               ; cylinder 0
    mov cl, 2               ; sector 2 (sectors count from 1; we are 1)
    mov dh, 0               ; head 0
    mov dl, [boot_drive]
    mov bx, STAGE2_ADDR     ; destination ES:BX = 0000:7E00
    int 0x13
    jnc .ok                 ; carry flag clear = success
    xor ah, ah              ; reset the disk and retry
    int 0x13
    dec di
    jnz .read
    mov si, msg_diskerr
    call print
    jmp halt

.ok:
    mov si, msg_loaded
    call print
    mov dl, [boot_drive]    ; hand the boot drive to stage 2
    jmp 0x0000:STAGE2_ADDR  ; transfer control

halt:
    cli
    hlt
    jmp halt

%include "io16.asm"

boot_drive: db 0
msg_stage1:  db '[stage1] Mehmet Linux boot sector running', 13, 10, 0
msg_loaded:  db '[stage1] stage 2 loaded at 0x7E00, jumping', 13, 10, 0
msg_diskerr: db '[stage1] DISK READ ERROR', 13, 10, 0

times 510-($-$$) db 0
dw 0xAA55
