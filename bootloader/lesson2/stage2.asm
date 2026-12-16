; =====================================================================
; Mehmet Linux - Lesson 2, stage 2 (loaded by stage 1 at 0x7E00)
;
; Every x86-64 CPU powers on in 16-bit real mode (1978 8086 compatible).
; There is no shortcut to 64-bit: the hardware requires this climb:
;
;   16-bit real mode  --(GDT + CR0.PE)-->  32-bit protected mode
;   32-bit protected  --(page tables + CR4.PAE + EFER.LME + CR0.PG)-->
;   64-bit long mode
;
; Linux's own boot code performs these same steps.
; =====================================================================
BITS 16
ORG 0x7E00

STAGE2_SECTORS equ 8
PML4_ADDR      equ 0x1000   ; page tables live in free low memory
PDPT_ADDR      equ 0x2000
PD_ADDR        equ 0x3000

stage2:
    mov si, msg_stage2
    call print

    ; ---- A20 via the "fast A20" port 0x92 (unlock memory > 1 MiB) ---
    in al, 0x92
    or al, 0x02
    and al, 0xFE            ; never set bit 0: that resets the machine!
    out 0x92, al
    mov si, msg_a20
    call print

    ; ---- 16 -> 32: load GDT, set CR0.PE, far jump ------------------
    mov si, msg_pm
    call print
    cli                     ; BIOS interrupts are 16-bit: none from now on
    lgdt [gdt_descriptor]
    mov eax, cr0
    or eax, 1               ; PE = Protection Enable
    mov cr0, eax
    jmp CODE32_SEG:pm_entry ; far jump reloads CS -> 32-bit code

%include "io16.asm"

; ---- GDT: the CPU's table of memory segments ------------------------
gdt_start:
    dq 0                                    ; 0x00 mandatory null
gdt_code32:
    dw 0xFFFF, 0x0000
    db 0x00, 10011010b, 11001111b, 0x00     ; 0x08 32-bit code, 4 GiB
gdt_data:
    dw 0xFFFF, 0x0000
    db 0x00, 10010010b, 11001111b, 0x00     ; 0x10 data, 4 GiB
gdt_code64:
    dw 0xFFFF, 0x0000
    db 0x00, 10011010b, 10101111b, 0x00     ; 0x18 64-bit code (L bit)
gdt_end:
gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start
CODE32_SEG equ gdt_code32 - gdt_start
DATA_SEG   equ gdt_data   - gdt_start
CODE64_SEG equ gdt_code64 - gdt_start

; =====================================================================
BITS 32
pm_entry:
    mov ax, DATA_SEG
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000

    mov esi, msg_in_pm
    call serial_puts32

    ; ---- does this CPU support 64-bit at all? CPUID 0x80000001 ------
    mov eax, 0x80000000
    cpuid
    cmp eax, 0x80000001
    jb .no_long_mode
    mov eax, 0x80000001
    cpuid
    test edx, 1 << 29       ; LM bit = "long mode supported"
    jz .no_long_mode

    ; ---- build page tables: identity-map the first 1 GiB ------------
    ; 64-bit mode REQUIRES paging. 4-level tables: PML4 -> PDPT -> PD.
    ; With 2 MiB "huge" pages we can stop at the PD level.
    mov edi, PML4_ADDR
    xor eax, eax
    mov ecx, 3 * 4096 / 4
    rep stosd                               ; zero all three tables
    mov dword [PML4_ADDR], PDPT_ADDR | 0x3  ; present + writable
    mov dword [PDPT_ADDR], PD_ADDR   | 0x3
    mov edi, PD_ADDR
    mov eax, 0x83                           ; present+writable+huge(2MiB)
    mov ecx, 512                            ; 512 x 2 MiB = 1 GiB
.map:
    mov [edi], eax
    add eax, 0x200000
    add edi, 8
    loop .map

    mov esi, msg_paging
    call serial_puts32

    ; ---- 32 -> 64 ----------------------------------------------------
    mov eax, PML4_ADDR
    mov cr3, eax            ; CR3 = where the page tables start
    mov eax, cr4
    or eax, 1 << 5          ; CR4.PAE = 64-bit page table entries
    mov cr4, eax
    mov ecx, 0xC0000080     ; EFER model-specific register
    rdmsr
    or eax, 1 << 8          ; EFER.LME = Long Mode Enable
    wrmsr
    mov eax, cr0
    or eax, 1 << 31         ; CR0.PG = turn paging on -> long mode active
    mov cr0, eax
    jmp CODE64_SEG:lm_entry ; far jump into a 64-bit code segment

.no_long_mode:
    mov esi, msg_no_lm
    call serial_puts32
.halt32:
    hlt
    jmp .halt32

serial_puts32:              ; ESI = 0-terminated string
    lodsb
    test al, al
    jz .done
    mov dx, 0x3FD
    mov ah, al
.wait:
    in al, dx
    test al, 0x20
    jz .wait
    mov al, ah
    mov dx, 0x3F8
    out dx, al
    jmp serial_puts32
.done:
    ret

; =====================================================================
BITS 64
DEFAULT ABS             ; plain absolute addresses (we are not position-independent)
lm_entry:
    mov ax, DATA_SEG
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov rsp, 0x90000

    ; clear the screen: 80x25 cells, each = char byte + colour byte
    mov rdi, 0xB8000
    mov rcx, 80*25
    mov ax, 0x1F20          ; space, white on blue
    rep stosw

    ; CPUID leaf 0: 12-byte vendor string in EBX, EDX, ECX
    xor eax, eax
    cpuid
    mov [vendor+0], ebx
    mov [vendor+4], edx
    mov [vendor+8], ecx

    mov rsi, line1
    mov rdi, 0xB8000 + (2*80 + 4)*2
    mov ah, 0x1E            ; yellow on blue
    call vga_print64
    mov rsi, line2
    mov rdi, 0xB8000 + (4*80 + 4)*2
    mov ah, 0x1F
    call vga_print64
    mov rsi, line3
    mov rdi, 0xB8000 + (5*80 + 4)*2
    call vga_print64
    mov rsi, line4
    mov rdi, 0xB8000 + (7*80 + 4)*2
    call vga_print64
    mov rsi, line5
    mov rdi, 0xB8000 + (9*80 + 4)*2
    mov ah, 0x1A            ; green on blue
    call vga_print64

.halt:
    hlt
    jmp .halt

; RSI = string, RDI = VGA cell, AH = colour. Also echoes to COM1.
vga_print64:
    lodsb
    test al, al
    jz .done
    mov [rdi], ax
    add rdi, 2
    call serial_putc64
    jmp vga_print64
.done:
    mov al, 13
    call serial_putc64
    mov al, 10
    call serial_putc64
    ret

serial_putc64:              ; AL = char, preserves everything
    push rdx
    push rax
    mov dx, 0x3FD
.wait:
    in al, dx
    test al, 0x20
    jz .wait
    pop rax
    mov dx, 0x3F8
    out dx, al
    pop rdx
    ret

msg_stage2: db '[stage2] running at 0x7E00 (16-bit real mode)', 13, 10, 0
msg_a20:    db '[stage2] A20 line enabled', 13, 10, 0
msg_pm:     db '[stage2] loading GDT, switching to 32-bit protected mode', 13, 10, 0
msg_in_pm:  db '[stage2] 32-bit protected mode OK, CPU supports 64-bit', 13, 10, 0
msg_paging: db '[stage2] page tables built (1 GiB identity map), enabling long mode', 13, 10, 0
msg_no_lm:  db '[stage2] ERROR: this CPU has no 64-bit long mode', 13, 10, 0

line1:  db 'MEHMET LINUX - Learning Edition 0.1', 0
line2:  db '[stage2] CPU is now in 64-bit long mode', 0
line3:  db '[stage2] path: 16-bit real -> 32-bit protected -> 64-bit long', 0
line4:  db '[stage2] CPU vendor (CPUID): '
vendor: db '????????????', 0
line5:  db '[stage2] Next: load a real Linux kernel. Halting.', 0

times STAGE2_SECTORS*512 - ($-$$) db 0
