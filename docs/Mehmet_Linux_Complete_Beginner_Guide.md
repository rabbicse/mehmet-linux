# Mehmet Linux: Complete Beginner Guide

Build a tiny operating system **from scratch** on Windows, one small step at a time: your own bootloader first, then the real Linux kernel.

## Contents

| Part | What you build | Result you see |
|---|---|---|
| 0 | Overview | — |
| 1 | Setup: Windows + Ubuntu WSL + tools | `nasm` and `qemu` work |
| 2 | Phase 1: one 512-byte boot program | `Hello from Mehmet Linux!` |
| 3 | Phase 2A: Stage 1 loads Stage 2 from disk | `Stage 2 loaded!` |
| 4 | Phase 2B: 16-bit → 32-bit CPU mode | Green 32-bit message |
| 5 | Phase 2C: 32-bit → 64-bit CPU mode | Yellow 64-bit message |
| 6 | Phase 3: real Linux 7.4 kernel + your C `/init` + ISO | `Welcome to Mehmet Linux!` in QEMU and VMware |
| 7 | Troubleshooting | Fixes for every error seen so far |

**Rule:** Do not start a part until the previous part's checkpoint works.

---

# Part 0 – Overview

## The big picture

```text
Phase 1   SeaBIOS → your 512-byte program
Phase 2A  SeaBIOS → Stage 1 → loads Stage 2 from disk
Phase 2B  Stage 2: 16-bit → 32-bit protected mode
Phase 2C  Stage 2: 32-bit → 64-bit long mode
Phase 3   GRUB → Linux kernel (you compile) → /init (you write in C)
```

Phases 1–2 teach **how a PC boots**. Phase 3 uses the **real Linux kernel**, which needs a standard bootloader (GRUB) instead of our learning bootloader.

## Two places on disk

| Place | Path in Ubuntu | Windows path | What is inside |
|---|---|---|---|
| **Project** (your work) | `/mnt/d/github/linux-os` | `D:\github\linux-os` | Your `.asm`, `.c`, configs, scripts, finished images |
| **Kernel workshop** | `/home/mehedi/tiny-linux` | `\\wsl$\Ubuntu\home\mehedi\tiny-linux` | Downloaded Linux kernel source and its build files |

## Final project layout

```text
linux-os/
├── bootloader/
│   ├── boot.asm               Phase 1
│   ├── stage1.asm             Phase 2 loader (sector 0)
│   └── stage2.asm             Phase 2 program (sectors 1–8)
├── applications/init/init.c   Phase 3: first Linux program (PID 1)
├── rootfs/initramfs.list      Phase 3: files packed into initramfs
├── iso/boot/grub/grub.cfg     Phase 3: GRUB menu
├── scripts/download-kernel.sh Phase 3: downloads the kernel
├── docs/                      this guide
└── build/                     everything generated (do not edit by hand)
```

## Three golden rules

1. **Type commands in the Ubuntu WSL terminal**, not PowerShell (except installing WSL).
2. **Check before you continue.** Every step shows "Expected" output. If yours differs, stop.
3. **QEMU boots the image file, not your source.** After editing, always rebuild and rewrite the image.

---

# Part 1 – Setup

## What each tool is

| Tool | Simple meaning |
|---|---|
| **WSL / Ubuntu** | Real Linux running inside Windows. All commands run here. |
| **Vim** | Text editor inside the terminal. |
| **NASM** | Assembler: turns assembly text (`.asm`) into raw machine-code bytes (`.bin`). It does **not** run them. |
| **QEMU** | A virtual PC. It boots your disk image. |
| **SeaBIOS** | The BIOS inside QEMU. Runs first, then loads your code. Its banner says "debian"/"ubuntu" — only a build label, not an OS. |
| **GCC** | C compiler (Phase 3). |

## Step 1. Install WSL (once, on a new machine)

Open **PowerShell as Administrator**:

```powershell
wsl --install
```

Restart if asked. Open **Ubuntu** from the Start menu and create a username and password. Already working? Skip.

## Step 2. Install the tools for Phases 1–2

From now on, use the **Ubuntu terminal**.

```bash
sudo apt update
sudo apt install -y nasm qemu-system-x86 vim
nasm -v
qemu-system-x86_64 --version
```

Both must print a version. When `sudo` asks for your password, nothing appears as you type. That is normal.

## Step 3. Create the project folder on D:

```bash
mkdir -p /mnt/d/github/linux-os
cd /mnt/d/github/linux-os
mkdir -p bootloader build docs scripts applications rootfs iso
pwd
```

Expected: `/mnt/d/github/linux-os`. `/mnt/d` in Ubuntu **is** your Windows `D:` drive.

> **Every new terminal:** run `cd /mnt/d/github/linux-os` first.

## Step 4. Vim in one minute

| Do this | Press |
|---|---|
| Open/create a file | `vim bootloader/boot.asm` (in terminal) |
| Start typing / pasting | `i` |
| Stop typing | `Esc` |
| Save and quit | `Esc` then `:wq` then `Enter` |
| Quit without saving | `Esc` then `:q!` then `Enter` |
| Delete everything | `Esc` then `:%d` then `Enter` |

Paste into the terminal: **right-click** or **Ctrl+Shift+V**. In VS Code, set line endings to **LF**.

## Step 5. Words you will meet

| Word | Meaning |
|---|---|
| **Byte** | 8 bits, a number 0–255 |
| **Hex** | Base 16. `0x41` = 65 = letter `A` |
| **Sector** | 512-byte block of a disk |
| **LBA** | Sector number from 0. LBA 0 = first sector |
| **Register** | Tiny storage inside the CPU: `AX`, `AL`, `SI`, `DL`… |
| **Disk image** | A normal file that QEMU treats as a hard disk |

✅ **Checkpoint:** `nasm -v` and `qemu-system-x86_64 --version` work, and `pwd` shows your project folder.

---

# Part 2 – Phase 1: Your first 512-byte boot program

**Goal:** a program the BIOS runs directly, with no OS, that prints `Hello from Mehmet Linux!`.

```text
Power on → BIOS (SeaBIOS) → reads first 512 bytes of the disk
         → copies them to RAM address 0x7C00 → CPU runs them
```

The BIOS only boots the sector if its **last two bytes are `55 aa`** (the boot signature).

## Step 1. Warm-up: see what NASM does

```bash
cd /mnt/d/github/linux-os
cat > build/nasm-demo.asm <<'END'
bits 16
mov al, 0x41
db 'Hi', 0
END
nasm -f bin build/nasm-demo.asm -o build/nasm-demo.bin
od -An -tx1 build/nasm-demo.bin
```

Expected: ` b0 41 48 69 00`

| Bytes | Line | Meaning |
|---|---|---|
| `b0 41` | `mov al, 0x41` | Instruction: put 0x41 in register AL |
| `48 69 00` | `db 'Hi', 0` | Data: letters H, i, then zero |
| none | `bits 16` | Note to NASM only, makes no bytes |

## Step 2. Write `bootloader/boot.asm`

```bash
vim bootloader/boot.asm
```

Press `i`, paste, then `Esc` `:wq` `Enter`:

```asm
[BITS 16]
[ORG 0x7C00]

start:
    ; Set up our own data segments and stack.
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti
    cld

    mov si, message

print_next:
    lodsb               ; Read byte at DS:SI into AL, then advance SI.
    test al, al
    jz halt             ; A zero byte marks the end of the string.

    out 0xE9, al        ; Optional: copy to QEMU debug console.

    mov ah, 0x0E        ; BIOS function: print one character.
    mov bx, 0x0007      ; Page 0, colour 7.
    push si
    int 0x10            ; Call BIOS: print the character in AL.
    pop si
    jmp print_next

halt:
    cli
.hang:
    hlt
    jmp .hang

message db 'Hello from Mehmet Linux!', 13, 10, 0

times 510 - ($ - $$) db 0
dw 0xAA55
```

## Step 3. Understand every part

| Code | What it does |
|---|---|
| `[BITS 16]` | CPU starts in 16-bit **real mode** |
| `[ORG 0x7C00]` | BIOS loads us at `0x7C00`; NASM calculates addresses from there. It does **not** load anything. |
| `cli` … `sti` | Pause interrupts while setting segments to 0 and the stack below our code |
| `cld` | Make `lodsb` move forward |
| `mov si, message` | SI = address of the first letter |
| `lodsb` | Copy one letter into AL; SI moves to the next |
| `test al, al` / `jz halt` | If the letter is 0, the message is done |
| `mov ah, 0x0E` + `int 0x10` | Ask the BIOS to print the letter in AL |
| `push si` / `pop si` | Protect our position during the BIOS call |
| `out 0xE9, al` | Also send the letter to QEMU's debug console |
| `hlt` | Stop the CPU. No shell — expected. |
| `13, 10` | New line |
| `times 510 - ($ - $$) db 0` | Fill zeros up to byte 510. `$` = here, `$$` = start |
| `dw 0xAA55` | Boot signature, stored as `55 aa`. Total = **512 bytes** |

## Step 4. Assemble and check

```bash
nasm -f bin bootloader/boot.asm -o build/boot.bin
stat -c '%n: %s bytes' build/boot.bin
od -An -tx1 -j 510 -N 2 build/boot.bin
```

Expected:

```text
build/boot.bin: 512 bytes
 55 aa
```

`-f bin` = raw bytes. `-o build/boot.bin` = output file (always in `build/`). `od -j 510 -N 2` = show the last 2 bytes.

## Step 5. Put it into a virtual hard disk

```bash
rm -f build/tiny-disk.img
truncate -s 16M build/tiny-disk.img
dd if=build/boot.bin of=build/tiny-disk.img bs=512 count=1 conv=notrunc
od -An -tx1 -j 510 -N 2 build/tiny-disk.img
cmp -n 512 build/boot.bin build/tiny-disk.img && echo "Boot sector OK"
```

Expected: ` 55 aa` and `Boot sector OK`.

| Command | Meaning |
|---|---|
| `truncate -s 16M` | Empty 16 MiB disk image file |
| `dd if=… of=…` | Copy **i**nput **f**ile to **o**utput **f**ile |
| `bs=512 count=1` | One 512-byte block (sector 0) |
| `conv=notrunc` | Do not shrink the image |
| `cmp -n 512` | Compare the first 512 bytes |

> ⚠️ `of=` must always be a `.img` file. Never `/dev/sda` — that is a real disk.
> ⚠️ Use the **same image name** in `dd` and QEMU, or you get "not a bootable disk".

We use a hard-disk image, not a floppy (floppies are obsolete, and Phase 2 reads more sectors).

## Step 6. Boot

```bash
qemu-system-x86_64 -drive file=build/tiny-disk.img,format=raw,if=ide -boot order=c,strict=on -nic none
```

| Option | Meaning |
|---|---|
| `format=raw` | Image is plain bytes |
| `if=ide` | Attach as hard disk |
| `-boot order=c,strict=on` | Boot from hard disk |
| `-nic none` | No network card → no network boot |

Expected: `Booting from Hard Disk...` then `Hello from Mehmet Linux!`. Close the window to stop.

No window? Use the terminal (`Ctrl+C` to exit):

```bash
qemu-system-x86_64 -drive file=build/tiny-disk.img,format=raw,if=ide -boot order=c,strict=on -nic none -display none -serial none -monitor none -debugcon stdio
```

## Step 7. Checkpoint

Change the message to `'I wrote my first boot sector!'`, then rebuild **and** rewrite the image:

```bash
nasm -f bin bootloader/boot.asm -o build/boot.bin
dd if=build/boot.bin of=build/tiny-disk.img bs=512 count=1 conv=notrunc
qemu-system-x86_64 -drive file=build/tiny-disk.img,format=raw,if=ide -boot order=c,strict=on -nic none
```

✅ **Phase 1 is done** when your new message appears. Do not change `boot.asm` later.

---

# Part 3 – Phase 2A: Two-stage bootloader

**Goal:** Stage 1 reads Stage 2 from disk into RAM and runs it.

The BIOS loads only **one** sector, which is too small. So the first sector's only job is to load more code.

```text
Disk image: build/phase2-disk.img
+---------------+----------------+--------
| LBA 0         | LBA 1          | empty
| Stage 1       | Stage 2        |
| bytes 0–511   | bytes 512–1023 |
+---------------+----------------+--------
```

| Program | On disk | In RAM | Loaded by | Needs `55 aa`? |
|---|---|---|---|---|
| Stage 1 | LBA 0 | `0x7C00` | SeaBIOS | **Yes** |
| Stage 2 | LBA 1 | `0x8000` | Stage 1 | No |

> **LBA 1** is a place on the **disk**; **0x8000** is a place in **RAM**. There is no filesystem: the BIOS reads a sector number, not a file name.

## Step 1. Write `bootloader/stage2.asm`

Your Phase 1 print program with small changes:

```bash
cd /mnt/d/github/linux-os
vim bootloader/stage2.asm
```

```asm
[BITS 16]
[ORG 0x8000]

start:
    xor ax, ax
    mov ds, ax
    cld
    mov si, message

print_next:
    lodsb
    test al, al
    jz halt
    out 0xE9, al
    mov ah, 0x0E
    mov bx, 0x0007
    push si
    int 0x10
    pop si
    jmp print_next

halt:
    cli
.hang:
    hlt
    jmp .hang

message db 'Stage 2 loaded!', 13, 10, 0

times 512 - ($ - $$) db 0
```

| Change vs `boot.asm` | Why |
|---|---|
| `[ORG 0x8000]` | Stage 1 loads it at 0x8000 |
| New message | Proves Stage 2 is printing |
| `times 512 …`, **no** `dw 0xAA55` | Fill one sector; only Stage 1 needs the signature |

## Step 2. Write `bootloader/stage1.asm`

```bash
vim bootloader/stage1.asm
```

```asm
[BITS 16]
[ORG 0x7C00]

    jmp 0x0000:start        ; Make sure CS = 0.

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti
    cld

    mov [boot_drive], dl    ; BIOS gives the boot drive number in DL.

    ; --- Does the BIOS support LBA reads? ---
    mov bx, 0x55AA
    mov ah, 0x41
    mov dl, [boot_drive]
    int 0x13
    jc no_extensions
    cmp bx, 0xAA55
    jne no_extensions
    test cx, 1
    jz no_extensions

    ; --- Read sectors described by disk_packet ---
    mov si, disk_packet
    mov ah, 0x42
    mov dl, [boot_drive]
    int 0x13
    jc read_error

    ; --- Run Stage 2 ---
    mov dl, [boot_drive]
    jmp 0x0000:0x8000

no_extensions:
    mov si, no_ext_msg
    jmp print_error

read_error:
    mov si, read_msg

print_error:
    lodsb
    test al, al
    jz halt
    out 0xE9, al
    mov ah, 0x0E
    mov bx, 0x0007
    push si
    int 0x10
    pop si
    jmp print_error

halt:
    cli
.hang:
    hlt
    jmp .hang

boot_drive db 0
no_ext_msg db 'Stage 1: BIOS LBA reads unavailable', 13, 10, 0
read_msg   db 'Stage 1: disk read failed', 13, 10, 0

align 4, db 0
disk_packet:                ; Disk Address Packet (16 bytes)
    db 0x10                 ; Packet size = 16
    db 0                    ; Reserved
    dw 1                    ; Number of sectors to read
    dw 0x8000               ; Destination offset  } RAM 0000:8000
    dw 0x0000               ; Destination segment }
    dq 1                    ; Start sector: LBA 1

times 510 - ($ - $$) db 0
dw 0xAA55
```

## Step 3. Understand Stage 1

| Part | What it does |
|---|---|
| `jmp 0x0000:start` | Some BIOSes start at `07C0:0000`; this makes it consistent |
| `mov [boot_drive], dl` | Save the BIOS boot drive number. `[ ]` = "memory at this label". Not your Windows D:. |
| `AH=0x41`, `int 0x13` | Ask: "Can you read by LBA?" |
| `disk_packet` | Request form: read **1** sector from **LBA 1** into **0000:8000**. `db`=1, `dw`=2, `dq`=8 bytes |
| `AH=0x42`, `int 0x13` | "BIOS, do the read described at DS:SI" |
| `jc` | Jump if carry set = BIOS reported failure |
| `jmp 0x0000:0x8000` | Reading only copies bytes; the jump **runs** them |

## Step 4. Check the files exist

```bash
ls -l bootloader/
```

You need `boot.asm`, `stage1.asm`, `stage2.asm`.

## Step 5. Assemble and check (one line at a time)

```bash
nasm -f bin bootloader/stage1.asm -o build/stage1.bin
nasm -f bin bootloader/stage2.asm -o build/stage2.bin
stat -c '%n: %s bytes' build/stage1.bin build/stage2.bin
od -An -tx1 -j 510 -N 2 build/stage1.bin
```

No output from `nasm` = success. Expected: both `512 bytes`, and ` 55 aa`.

## Step 6. Build the disk image

These commands go in the **terminal**, not inside any `.asm` file.

```bash
rm -f build/phase2-disk.img
truncate -s 16M build/phase2-disk.img
dd if=build/stage1.bin of=build/phase2-disk.img bs=512 count=1 conv=notrunc
dd if=build/stage2.bin of=build/phase2-disk.img bs=512 count=1 seek=1 conv=notrunc
```

| Command | Writes at | Sector |
|---|---|---|
| 1st `dd` (no seek) | byte 0 | LBA 0 = Stage 1 |
| 2nd `dd` (`seek=1`) | byte 512 | LBA 1 = Stage 2 |

`seek=1` = skip one 512-byte block in the output first. Without it, Stage 2 overwrites Stage 1.

## Step 7. Verify the image

```bash
od -An -tx1 -j 510 -N 2 build/phase2-disk.img
cmp -n 512 build/stage1.bin build/phase2-disk.img && echo "Stage 1 OK"
cmp -n 512 -i 0:512 build/stage2.bin build/phase2-disk.img && echo "Stage 2 OK"
```

Expected: ` 55 aa`, `Stage 1 OK`, `Stage 2 OK`. `-i 0:512` = skip 0 bytes in `stage2.bin` and 512 in the image. **Do not boot until all three match.**

## Step 8. Boot

```bash
qemu-system-x86_64 -drive file=build/phase2-disk.img,format=raw,if=ide -boot order=c,strict=on -nic none
```

Expected: `Stage 2 loaded!` — that text exists only in Stage 2, so the disk read and jump worked.

## Step 9. Checkpoint

Change Stage 2's message to `'I loaded my second sector!'`, then rebuild only Stage 2:

```bash
nasm -f bin bootloader/stage2.asm -o build/stage2.bin
dd if=build/stage2.bin of=build/phase2-disk.img bs=512 count=1 seek=1 conv=notrunc
```

✅ **Phase 2A is done** when the new message appears without touching Stage 1.

---

# Part 4 – Phase 2B: Switch to 32-bit protected mode

**Goal:** Stage 2 prints in 16-bit mode, switches the CPU to **32-bit protected mode**, then prints by writing directly to screen memory. **Stage 1 does not change.**

| | Real mode (16-bit) | Protected mode (32-bit) |
|---|---|---|
| Registers | `AX`, `SI` | `EAX`, `ESI` |
| Memory reachable | ~1 MB | up to 4 GB |
| BIOS calls (`int 0x10`) | Work | **Do not work** |
| Printing | Ask the BIOS | Write to `0xB8000` |

**The 5 steps of the switch:** (1) enable A20, (2) load the GDT, (3) set `CR0` bit 0, (4) far jump into 32-bit code, (5) load data segments and stack.

## Step 1. Back up

```bash
cd /mnt/d/github/linux-os
cp bootloader/stage1.asm bootloader/stage1-phase2a.asm
cp bootloader/stage2.asm bootloader/stage2-phase2a.asm
```

## Step 2. Write the new `bootloader/stage2.asm`

Clear the file and paste:

```asm
[BITS 16]
[ORG 0x8000]

; ===================== 16-bit part =====================
start:
    xor ax, ax
    mov ds, ax
    cld

    mov si, msg16
    call print16            ; Print with the BIOS while we still can

    ; 1. Enable A20 (fast A20, port 0x92)
    in al, 0x92
    or al, 00000010b        ; bit 1 = A20 on
    and al, 11111110b       ; bit 0 must stay 0 (it resets the PC)
    out 0x92, al

    ; 2. Load the GDT
    cli
    lgdt [gdt_descriptor]

    ; 3. Protected mode on
    mov eax, cr0
    or eax, 1
    mov cr0, eax

    ; 4. Far jump into 32-bit code
    jmp CODE_SEG:pm_start

print16:
    lodsb
    test al, al
    jz .done
    out 0xE9, al
    mov ah, 0x0E
    mov bx, 0x0007
    push si
    int 0x10
    pop si
    jmp print16
.done:
    ret

; ===================== GDT =====================
gdt_start:
    dq 0                        ; Null descriptor (required)
gdt_code:                       ; Code: base 0, limit 4 GB
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 10011010b                ; present, ring 0, code, readable
    db 11001111b                ; 4 KB granularity, 32-bit
    db 0x00
gdt_data:                       ; Data: base 0, limit 4 GB
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 10010010b                ; present, ring 0, data, writable
    db 11001111b
    db 0x00
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

CODE_SEG equ gdt_code - gdt_start   ; 0x08
DATA_SEG equ gdt_data - gdt_start   ; 0x10

; ===================== 32-bit part =====================
[BITS 32]
pm_start:
    ; 5. Data segments and stack
    mov ax, DATA_SEG
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000

    mov esi, msg32
    mov edi, 0xB8000 + (10 * 160)   ; row 10
.next:
    lodsb
    test al, al
    jz .done
    out 0xE9, al
    mov ah, 0x0A                    ; light green
    mov [edi], ax                   ; char + colour
    add edi, 2
    jmp .next
.done:
    mov al, 10
    out 0xE9, al
.hang:
    hlt
    jmp .hang

msg16 db 'Stage 2: 16-bit real mode', 13, 10, 0
msg32 db 'Stage 2: 32-bit protected mode!', 0

times 512 - ($ - $$) db 0
```

## Step 3. Understand the new parts

**A20:** port `0x92` bit 1 turns A20 on; bit 0 must stay 0 or the PC resets.

**GDT (Global Descriptor Table):**

| Entry | Selector | Meaning |
|---|---|---|
| Null | `0x00` | Required, never used |
| Code | `0x08` | Executable, address 0 to 4 GB |
| Data | `0x10` | Read/write, address 0 to 4 GB |

Both start at 0 and cover 4 GB ("flat" memory): address `0xB8000` really means `0xB8000`. The selector is the entry's byte offset (8 bytes per entry).

**CR0 + far jump:** CR0 bit 0 = protected mode on. `jmp CODE_SEG:pm_start` loads CS = `0x08`, and the CPU runs 32-bit code. `[BITS 32]` tells NASM to emit 32-bit instructions from there.

**Screen memory:** text screen starts at `0xB8000`. Each cell = 2 bytes (letter, colour). One row = 160 bytes. Row 10 avoids SeaBIOS text.

**No `sti`:** BIOS interrupt handlers cannot run in 32-bit mode, and we have none yet.

## Step 4. Assemble, write sector 1, verify

```bash
nasm -f bin bootloader/stage2.asm -o build/stage2.bin
stat -c '%n: %s bytes' build/stage2.bin
dd if=build/stage2.bin of=build/phase2-disk.img bs=512 count=1 seek=1 conv=notrunc
cmp -n 512 build/stage1.bin build/phase2-disk.img && echo "Stage 1 OK"
cmp -n 512 -i 0:512 build/stage2.bin build/phase2-disk.img && echo "Stage 2 OK"
```

## Step 5. Boot

```bash
qemu-system-x86_64 -drive file=build/phase2-disk.img,format=raw,if=ide -boot order=c,strict=on -nic none -no-reboot
```

`-no-reboot`: if the CPU crashes, QEMU stops instead of looping. Expected: the 16-bit line, then a **green** `Stage 2: 32-bit protected mode!` on row 10, written without the BIOS.

## Step 6. Checkpoint

Change colour `0x0A` → `0x1F` and row `10` → `12`, rebuild (Step 4), boot.

✅ **Phase 2B is done** when the message shows in the new colour and row.

---

# Part 5 – Phase 2C: Switch to 64-bit long mode

**Goal:** Stage 2 goes 16-bit → 32-bit → 64-bit and prints in each mode.

**What is new:**

1. **Stage 2 is bigger:** 8 sectors (4096 bytes), so Stage 1 loads 8 sectors.
2. **Long mode needs paging:** an address-translation table. We **identity-map** the first 2 MB (address X → RAM X), which covers our code (`0x8000`) and the screen (`0xB8000`).

| Address | Table | Points to |
|---|---|---|
| `0x1000` | PML4 (level 4) | PDPT |
| `0x2000` | PDPT (level 3) | PD |
| `0x3000` | PD (level 2) | one 2 MB page at address 0 |

Memory map: `0x0000–0x04FF` BIOS data · `0x1000–0x3FFF` page tables · `0x7C00` Stage 1 · `0x8000–0x8FFF` Stage 2 · `0x90000` stack · `0xB8000` screen.

## Step 1. Back up

```bash
cd /mnt/d/github/linux-os
cp bootloader/stage2.asm bootloader/stage2-phase2b.asm
```

## Step 2. Stage 1: load 8 sectors

In `bootloader/stage1.asm`, inside `disk_packet`, change `dw 1` to:

```asm
    dw 8                    ; Number of sectors to read
```

Nothing else changes.

## Step 3. Write the new `bootloader/stage2.asm`

Clear the file and paste:

```asm
[BITS 16]
[ORG 0x8000]

; ======================= 16-bit real mode =======================
start:
    xor ax, ax
    mov ds, ax
    cld

    mov si, msg16
    call print16

    ; Does the CPU support 64-bit long mode?
    mov eax, 0x80000000
    cpuid
    cmp eax, 0x80000001
    jb no_long_mode
    mov eax, 0x80000001
    cpuid
    test edx, (1 << 29)         ; bit 29 = long mode
    jz no_long_mode

    ; A20
    in al, 0x92
    or al, 00000010b
    and al, 11111110b
    out 0x92, al

    ; Enter 32-bit protected mode
    cli
    lgdt [gdt_descriptor]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp CODE32_SEG:pm_start

no_long_mode:
    mov si, msg_no_lm
    call print16
.hang:
    cli
    hlt
    jmp .hang

print16:
    lodsb
    test al, al
    jz .done
    out 0xE9, al
    mov ah, 0x0E
    mov bx, 0x0007
    push si
    int 0x10
    pop si
    jmp print16
.done:
    ret

; ============================ GDT ============================
gdt_start:
    dq 0                                ; 0x00 null
gdt_code32:                             ; 0x08 32-bit code
    dw 0xFFFF, 0x0000
    db 0x00, 10011010b, 11001111b, 0x00
gdt_data:                               ; 0x10 data
    dw 0xFFFF, 0x0000
    db 0x00, 10010010b, 11001111b, 0x00
gdt_code64:                             ; 0x18 64-bit code (L bit = 1)
    dw 0xFFFF, 0x0000
    db 0x00, 10011010b, 10101111b, 0x00
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

CODE32_SEG equ gdt_code32 - gdt_start
DATA_SEG   equ gdt_data   - gdt_start
CODE64_SEG equ gdt_code64 - gdt_start

; ===================== 32-bit protected mode =====================
[BITS 32]
pm_start:
    mov ax, DATA_SEG
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000

    mov esi, msg32
    mov edi, 0xB8000 + (10 * 160)   ; row 10
    mov ah, 0x0A                    ; light green
    call print_vga32

    ; ---- Page tables at 0x1000, 0x2000, 0x3000 ----
    mov edi, 0x1000
    xor eax, eax
    mov ecx, 3 * 4096 / 4
    rep stosd                       ; zero all three tables

    mov dword [0x1000], 0x2003      ; PML4[0] -> PDPT
    mov dword [0x2000], 0x3003      ; PDPT[0] -> PD
    mov dword [0x3000], 0x0083      ; PD[0]   -> 2 MB page at 0

    ; ---- Long mode on ----
    mov eax, 0x1000
    mov cr3, eax                    ; CR3 = PML4 address

    mov eax, cr4
    or eax, (1 << 5)                ; PAE
    mov cr4, eax

    mov ecx, 0xC0000080             ; EFER
    rdmsr
    or eax, (1 << 8)                ; LME
    wrmsr

    mov eax, cr0
    or eax, (1 << 31)               ; Paging
    mov cr0, eax

    jmp CODE64_SEG:lm_start

; ESI = string, EDI = screen address, AH = colour
print_vga32:
.next:
    lodsb
    test al, al
    jz .done
    out 0xE9, al
    mov [edi], ax
    add edi, 2
    jmp .next
.done:
    mov al, 10
    out 0xE9, al
    ret

; ======================= 64-bit long mode =======================
[BITS 64]
lm_start:
    mov ax, DATA_SEG
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov rsp, 0x90000

    mov rsi, msg64
    mov rdi, 0xB8000 + (12 * 160)   ; row 12
    mov ah, 0x0E                    ; yellow
.next:
    lodsb
    test al, al
    jz .done
    out 0xE9, al
    mov [rdi], ax
    add rdi, 2
    jmp .next
.done:
    mov al, 10
    out 0xE9, al
.hang:
    hlt
    jmp .hang

msg16     db 'Stage 2: 16-bit real mode', 13, 10, 0
msg_no_lm db 'Stage 2: this CPU has no 64-bit long mode', 13, 10, 0
msg32     db 'Stage 2: 32-bit protected mode', 0
msg64     db 'Stage 2: 64-bit long mode! Hello from Mehmet Linux', 0

times 4096 - ($ - $$) db 0
```

## Step 4. Understand the new parts

**CPUID:** asks the CPU about its features. Function `0x80000001`, `EDX` bit 29 = long mode supported.

**GDT entry `0x18`:** like 32-bit code, but flags `10101111b` set the **L bit** (64-bit).

| Page entry | Meaning |
|---|---|
| `0x2003` | address `0x2000` + present + writable |
| `0x3003` | address `0x3000` + present + writable |
| `0x0083` | address `0` + present + writable + **2 MB page** |

| Register | Bit | Name | Meaning |
|---|---|---|---|
| `CR4` | 5 | PAE | Page format needed by long mode |
| `EFER` (MSR `0xC0000080`) | 8 | LME | Allow long mode |
| `CR0` | 31 | PG | Paging on → long mode active |

`rdmsr`/`wrmsr` read/write a model-specific register (number in `ECX`, value in `EDX:EAX`).

## Step 5. Assemble and check

```bash
nasm -f bin bootloader/stage1.asm -o build/stage1.bin
nasm -f bin bootloader/stage2.asm -o build/stage2.bin
stat -c '%n: %s bytes' build/stage1.bin build/stage2.bin
od -An -tx1 -j 510 -N 2 build/stage1.bin
```

Expected: Stage 1 `512 bytes`, Stage 2 **`4096 bytes`**, and ` 55 aa`.

## Step 6. Rebuild the whole image

```bash
rm -f build/phase2-disk.img
truncate -s 16M build/phase2-disk.img
dd if=build/stage1.bin of=build/phase2-disk.img bs=512 count=1 conv=notrunc
dd if=build/stage2.bin of=build/phase2-disk.img bs=512 count=8 seek=1 conv=notrunc
od -An -tx1 -j 510 -N 2 build/phase2-disk.img
cmp -n 512 build/stage1.bin build/phase2-disk.img && echo "Stage 1 OK"
cmp -n 4096 -i 0:512 build/stage2.bin build/phase2-disk.img && echo "Stage 2 OK"
```

Note `count=8` and `cmp -n 4096`.

## Step 7. Boot

```bash
qemu-system-x86_64 -drive file=build/phase2-disk.img,format=raw,if=ide -boot order=c,strict=on -nic none -no-reboot
```

Expected: the 16-bit line, a **green** 32-bit line (row 10), and a **yellow** `Stage 2: 64-bit long mode! Hello from Mehmet Linux` (row 12).

## Step 8. Checkpoint

Change `msg64` and colour `0x0E` → `0x4F`:

```bash
nasm -f bin bootloader/stage2.asm -o build/stage2.bin
dd if=build/stage2.bin of=build/phase2-disk.img bs=512 count=8 seek=1 conv=notrunc
```

✅ **Phase 2 is done:** `SeaBIOS → Stage 1 → Stage 2: 16-bit → 32-bit → 64-bit`.

---

# Part 6 – Phase 3: Boot the real Linux kernel (7.x)

**Goal:** Compile the official Linux kernel, write the first program it runs (`/init`, in C), and make a bootable ISO for QEMU and VMware.

Final result:

```text
==================================
   Welcome to Mehmet Linux!
==================================
Kernel: Linux 7.4.0-tiny (x86_64)
I am PID 1
```

## The big picture

```text
Phase 2:  SeaBIOS → Stage 1 → Stage 2 → your 64-bit code
Phase 3:  BIOS → GRUB → Linux kernel → initramfs → /init (your C program)
```

| Piece | What it is | Who makes it |
|---|---|---|
| **GRUB** | Bootloader. Same job as your Stage 1+2, but follows Linux's boot rules. | Ubuntu package |
| **Kernel (`bzImage`)** | Core of the OS: hardware, memory, processes. | **You compile it** |
| **initramfs** | Small archive the kernel unpacks into RAM as its first filesystem. | **You build it** |
| **`/init`** | First program the kernel starts. It is **PID 1**. | **You write it in C** |

> **Rule:** PID 1 must never exit, or the kernel panics.

---

### Part 6.1 – Why a separate `~/tiny-linux` folder?

Your project stays on D:. `~/tiny-linux` only holds the **downloaded Linux kernel source** and its build files. You write nothing there.

Think **workshop vs showroom**:

| | `D:\github\linux-os` (showroom) | `~/tiny-linux` (workshop) |
|---|---|---|
| Contents | Your code + finished `bzImage`, ISO | Linux kernel source + build files |
| Written by | You | Linux kernel developers |
| Size | A few MB | Several GB |
| On GitHub? | Yes | No |
| Filesystem | Windows NTFS (`/mnt/d`) | Ubuntu's Linux disk (`/home/mehedi`) |

Why not compile on D:?

1. **File names:** Linux treats `xt_CONNMARK.h` and `xt_connmark.h` as two files. The kernel has such files. Windows normally treats them as one.
2. **Linux features:** The build uses symbolic links and Unix permissions; these do not work reliably on a Windows drive.
3. **Speed:** The build touches tens of thousands of files. WSL is much slower on `/mnt/d`.

```text
~/tiny-linux/linux-7.4/            ← compile here
        │  cp arch/x86/boot/bzImage
        ▼
D:\github\linux-os\build\bzImage   ← finished kernel in your project
```

You can browse the workshop from Windows: `\\wsl$\Ubuntu\home\mehedi\tiny-linux`.

---

### Part 6.2 – Install the tools

```bash
sudo apt update
sudo apt install -y build-essential bc bison flex libssl-dev libelf-dev \
  libncurses-dev cpio xz-utils curl python3 file \
  grub-pc-bin grub-common xorriso mtools qemu-system-x86
```

| Package | Why |
|---|---|
| `build-essential` | `gcc`, `make` |
| `bc bison flex libssl-dev libelf-dev` | Kernel build needs them |
| `libncurses-dev` | Kernel menu (`make menuconfig`) |
| `cpio` | initramfs format |
| `grub-pc-bin grub-common` | GRUB for BIOS boot |
| `xorriso mtools` | Create the ISO |

Need about **5 GB free**: `df -h ~`.

---

### Part 6.3 – Download the kernel with a script

### Step 1. Create `scripts/download-kernel.sh`

```bash
mkdir -p /mnt/d/github/linux-os/scripts
vim /mnt/d/github/linux-os/scripts/download-kernel.sh
```

Paste, save:

```bash
#!/usr/bin/env bash
#
# download-kernel.sh
# Downloads the official Linux kernel source into ~/tiny-linux
#
# Usage:
#   bash scripts/download-kernel.sh          -> latest stable kernel
#   bash scripts/download-kernel.sh 7.4      -> a specific version
#

set -euo pipefail

WORKDIR="$HOME/tiny-linux"
VERSION="${1:-}"

# 1. Check required tools
for tool in curl tar python3; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "ERROR: '$tool' is not installed."
        echo "Run: sudo apt install -y curl tar python3 xz-utils"
        exit 1
    fi
done

# 2. Find the download link
if [ -z "$VERSION" ]; then
    echo ">> Asking kernel.org for the latest stable version..."
    KURL=$(curl -fsSL https://www.kernel.org/releases.json | python3 -c '
import json, sys
d = json.load(sys.stdin)
v = d["latest_stable"]["version"]
print(next(r["source"] for r in d["releases"] if r["version"] == v))')
else
    MAJOR="${VERSION%%.*}"
    KURL="https://cdn.kernel.org/pub/linux/kernel/v${MAJOR}.x/linux-${VERSION}.tar.xz"
fi

TARBALL="$(basename "$KURL")"
SRCNAME="${TARBALL%.tar.xz}"
KSRC="$WORKDIR/$SRCNAME"

echo ">> Kernel version : ${SRCNAME#linux-}"
echo ">> Download link  : $KURL"
echo ">> Workshop folder: $WORKDIR"

# 3. Download (skip if already there)
mkdir -p "$WORKDIR"
cd "$WORKDIR"
if [ -f "$TARBALL" ]; then
    echo ">> $TARBALL already downloaded, skipping."
else
    echo ">> Downloading $TARBALL ..."
    curl -fL --progress-bar -o "$TARBALL.part" "$KURL"
    mv "$TARBALL.part" "$TARBALL"
fi

# 4. Extract (skip if already there)
if [ -f "$KSRC/Makefile" ]; then
    echo ">> $SRCNAME already extracted, skipping."
else
    echo ">> Extracting (this takes a minute)..."
    tar -xf "$TARBALL"
fi

# 5. Verify
if [ ! -f "$KSRC/Makefile" ]; then
    echo "ERROR: Extraction failed. $KSRC/Makefile not found."
    exit 1
fi

# 6. Save the source path for later steps
echo "$KSRC" > "$WORKDIR/ksrc.txt"

echo
echo "======================================================"
echo " Done. Kernel source is ready:"
echo "   $KSRC"
echo
echo " In every new terminal, run:"
echo "   KSRC=\$(cat ~/tiny-linux/ksrc.txt)"
echo "   P=/mnt/d/github/linux-os"
echo
echo " Next step:"
echo "   cd \"\$KSRC\" && make x86_64_defconfig"
echo "======================================================"
```

| Part | What it does |
|---|---|
| `set -euo pipefail` | Stop at the first error |
| Find link | Latest stable from kernel.org, or the version you give |
| `.part` file | A broken download never looks finished |
| Skip checks | Running again does not re-download |
| `ksrc.txt` | Remembers the source path for later |

### Step 2. Run it (use `bash`, not `sh`)

On Ubuntu, `sh` is a simpler shell. Always run the script with `bash`.

```bash
cd /mnt/d/github/linux-os
bash scripts/download-kernel.sh
```

Expected:

```text
>> Kernel version : 7.4
>> Download link  : https://cdn.kernel.org/pub/linux/kernel/v7.x/linux-7.4.tar.xz
...
 Done. Kernel source is ready:
   /home/mehedi/tiny-linux/linux-7.4
```

Run it again and it says "already downloaded, skipping".

### Step 3. Set the two path variables ⚠️

The script runs in its **own** shell; its variables disappear when it ends. Set them in **your** terminal:

```bash
KSRC=$(cat ~/tiny-linux/ksrc.txt)
P=/mnt/d/github/linux-os
echo "$KSRC"
echo "$P"
```

Expected:

```text
/home/mehedi/tiny-linux/linux-7.4
/mnt/d/github/linux-os
```

If you skip this, `cd "$KSRC"` fails with `bash: cd: null directory`.

**Make it automatic (once):**

```bash
echo 'KSRC=$(cat ~/tiny-linux/ksrc.txt 2>/dev/null)' >> ~/.bashrc
echo 'P=/mnt/d/github/linux-os' >> ~/.bashrc
source ~/.bashrc
```

`~/.bashrc` runs every time a terminal opens.

| Variable | Means |
|---|---|
| `$KSRC` | Kernel workshop (`~/tiny-linux/linux-7.4`) |
| `$P` | Your project (`/mnt/d/github/linux-os`) |

---

### Part 6.4 – Configure and compile the kernel

### Step 4. Start from the standard 64-bit config

```bash
cd "$KSRC"
make x86_64_defconfig
```

Expected ending: `# configuration written to .config`.

`defconfig` = the kernel's standard options for 64-bit PCs (serial port, screen, disks, initramfs).

### Step 5. Turn on the options we need

```bash
scripts/config --enable BLK_DEV_INITRD
scripts/config --enable DEVTMPFS
scripts/config --enable DEVTMPFS_MOUNT
scripts/config --enable SERIAL_8250_CONSOLE
scripts/config --set-str LOCALVERSION "-tiny"
make olddefconfig
grep -E 'BLK_DEV_INITRD|DEVTMPFS=|DEVTMPFS_MOUNT|SERIAL_8250_CONSOLE|LOCALVERSION=' .config
```

Expected:

```text
CONFIG_LOCALVERSION="-tiny"
CONFIG_BLK_DEV_INITRD=y
CONFIG_DEVTMPFS=y
CONFIG_DEVTMPFS_MOUNT=y
CONFIG_SERIAL_8250_CONSOLE=y
```

| Option | Why |
|---|---|
| `BLK_DEV_INITRD` | Kernel can load an initramfs |
| `DEVTMPFS` | Kernel creates `/dev` device files |
| `SERIAL_8250_CONSOLE` | Kernel messages go to serial → your terminal |
| `LOCALVERSION "-tiny"` | Adds `-tiny` to the version, so you recognise your own build |

Optional: browse all options with `make menuconfig` (arrows, `Space`, `Esc Esc`).

### Step 6. Compile

```bash
make -j"$(nproc)" bzImage
```

`-j"$(nproc)"` = use all CPU cores. Takes **10–40 minutes**. Expected end:

```text
Kernel: arch/x86/boot/bzImage is ready
```

Copy it to your project:

```bash
mkdir -p "$P/build"
cp arch/x86/boot/bzImage "$P/build/bzImage"
ls -lh "$P/build/bzImage"
make -s kernelrelease
```

Expected version: `7.4.0-tiny` (version `7.4` is reported as `7.4.0`).

If the build fails, read the last 20 lines; usually a package is missing. Install it and run the same `make` again — it continues where it stopped.

### Step 7. Boot the kernel alone (expected to fail)

```bash
qemu-system-x86_64 -kernel "$P/build/bzImage" -append "console=ttyS0" -nographic -no-reboot
```

| Option | Meaning |
|---|---|
| `-kernel` | QEMU loads the kernel directly (no GRUB) |
| `console=ttyS0` | Linux prints to the serial port |
| `-nographic` | Serial port shown in your terminal |

At the end you see:

```text
VFS: Cannot open root device "" or unknown-block(0,0): error -19
Kernel panic - not syncing: VFS: Unable to mount root fs on unknown-block(0,0)
```

✅ **Expected.** The kernel works but has no filesystem and no `/init`.

How to read the log:

| Log line | Meaning |
|---|---|
| `Linux version 7.4.0-tiny (mehedi@Rabbi-D) ... gcc ...` | **Your** kernel, built on your machine |
| `Command line: console=ttyS0` | The option you passed with `-append` |
| `Memory: …K available` | RAM found (QEMU default ≈ 128 MB) |
| `devtmpfs: initialized` | Your `DEVTMPFS` option works |
| `ttyS0 … is a 16550A` | Serial console driver loaded, so you can read this log |
| `Cannot open root device ""` | No root filesystem and no initramfs given |
| `Kernel panic … Unable to mount root fs` | Nowhere to find `/init`, so the kernel stops |

**Exit `-nographic`:** press `Ctrl+A`, release, then `X`.

---

### Part 6.5 – Write `/init` in C

### Step 8. Create `applications/init/init.c`

```bash
mkdir -p "$P/applications/init"
vim "$P/applications/init/init.c"
```

Paste, save:

```c
#include <stdio.h>
#include <unistd.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/utsname.h>

int main(void)
{
    /* Mount the kernel's virtual filesystems */
    mkdir("/proc", 0555);
    mount("proc", "/proc", "proc", 0, NULL);

    mkdir("/sys", 0555);
    mount("sysfs", "/sys", "sysfs", 0, NULL);

    mkdir("/dev", 0755);
    mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);

    /* Ask the kernel who it is */
    struct utsname u;
    uname(&u);

    printf("\n");
    printf("==================================\n");
    printf("   Welcome to Mehmet Linux!\n");
    printf("==================================\n");
    printf("Kernel: %s %s (%s)\n", u.sysname, u.release, u.machine);
    printf("I am PID %d\n", getpid());
    fflush(stdout);

    /* PID 1 must never exit */
    for (;;)
        sleep(60);

    return 0;
}
```

| Code | Meaning |
|---|---|
| `mount("proc", …)` | `/proc` = list of processes |
| `mount("sysfs", …)` | `/sys` = list of devices |
| `mount("devtmpfs", …)` | `/dev` = device files |
| `uname()` | Kernel name, version, CPU type |
| `getpid()` | Our process ID → should be **1** |
| `for (;;) sleep(60);` | Keep PID 1 alive forever |

### Step 9. Compile statically

```bash
cd "$P"
gcc -static -O2 -o build/init applications/init/init.c
file build/init
```

Must show **`statically linked`**. The initramfs has no libraries, so the program must contain everything itself.

---

### Part 6.6 – Build the initramfs

### Step 10. Why `/dev/console` matters

The kernel connects PID 1's output to `/dev/console`. If it is missing, `printf` goes nowhere. Creating device files normally needs root, so we use the small tool **`gen_init_cpio`**, which builds the archive from a text list without root.

### Step 11. Write `rootfs/initramfs.list`

```bash
mkdir -p "$P/rootfs"
vim "$P/rootfs/initramfs.list"
```

Paste, save:

```text
dir  /dev                0755 0 0
nod  /dev/console        0600 0 0 c 5 1
dir  /proc               0755 0 0
dir  /sys                0755 0 0
file /init  /mnt/d/github/linux-os/build/init  0755 0 0
```

| Line | Meaning |
|---|---|
| `dir /dev 0755 0 0` | Folder, owner root (0), group root (0) |
| `nod /dev/console … c 5 1` | Character device 5,1 = console |
| `file /init <path> 0755 0 0` | Your program becomes `/init`, executable |

### Step 12. Compile the `gen_init_cpio` tool (once)

In kernel 7.4 the ready-made tool is **not** at `usr/gen_init_cpio`, and `make usr/gen_init_cpio` fails with `No rule to make target`. It is one small C file in the kernel source, so compile it yourself:

```bash
SRC=$(find "$KSRC" -name 'gen_init_cpio.c' | head -n 1)
echo "$SRC"
gcc -O2 -o "$P/build/gen_init_cpio" "$SRC"
ls -l "$P/build/gen_init_cpio"
```

Expected: a path like `/home/mehedi/tiny-linux/linux-7.4/usr/gen_init_cpio.c`, then the new tool in `build/`.

### Step 13. Build the initramfs and check it

```bash
rm -f "$P/build/initramfs.cpio.gz"
"$P/build/gen_init_cpio" "$P/rootfs/initramfs.list" | gzip -9 > "$P/build/initramfs.cpio.gz"
ls -lh "$P/build/initramfs.cpio.gz"
zcat "$P/build/initramfs.cpio.gz" | cpio -itv
```

**Check the size:** several hundred KB. If it is about **20 bytes**, the archive is empty because the tool failed. Read the error and fix it first.

The listing should show:

```text
drwxr-xr-x ... dev
crw------- ... dev/console
drwxr-xr-x ... proc
drwxr-xr-x ... sys
-rwxr-xr-x ... init
```

**No `gen_init_cpio.c` found?** Use `cpio` with `sudo` instead:

```bash
rm -rf "$P/build/rootfs_stage"
mkdir -p "$P/build/rootfs_stage"/{dev,proc,sys}
cp "$P/build/init" "$P/build/rootfs_stage/init"
cd "$P/build/rootfs_stage"
sudo mknod -m 600 dev/console c 5 1
find . | sudo cpio -o -H newc --owner=0:0 | gzip -9 > "$P/build/initramfs.cpio.gz"
cd "$P"
```

### Step 14. Boot kernel + your `/init`

```bash
qemu-system-x86_64 \
  -kernel "$P/build/bzImage" \
  -initrd "$P/build/initramfs.cpio.gz" \
  -append "console=ttyS0" \
  -nographic -no-reboot
```

Expected:

```text
==================================
   Welcome to Mehmet Linux!
==================================
Kernel: Linux 7.4.0-tiny (x86_64)
I am PID 1
```

🎉 Your compiled kernel ran your program as PID 1. Exit: `Ctrl+A`, then `X`.

> ⚠️ **Do not forget `-nographic`.** With `console=ttyS0` but no `-nographic`, QEMU opens a window that shows only the screen. It stops at `Booting the kernel…` and your text is invisible, because it went to the serial port.

**Prefer the QEMU window?** Send output to the screen instead:

```bash
qemu-system-x86_64 \
  -kernel "$P/build/bzImage" \
  -initrd "$P/build/initramfs.cpio.gz" \
  -append "console=tty0" \
  -nic none -no-reboot
```

| `-append` | Output goes to | QEMU option needed |
|---|---|---|
| `console=ttyS0` | Serial port | `-nographic` (shows it in the terminal) |
| `console=tty0` | Screen | none (shows it in the window) |

Lines like `iPXE…`, `No EFI environment detected`, `KASLR using RDTSC` and `Decompressing Linux… done` are normal. After `Booting the kernel`, output appears only on the console you chose.

---

### Part 6.7 – Bootable ISO with GRUB

A real PC (or VMware) needs a bootloader. GRUB does that.

### Step 15. Write `iso/boot/grub/grub.cfg`

```bash
mkdir -p "$P/iso/boot/grub"
vim "$P/iso/boot/grub/grub.cfg"
```

Paste, save:

```text
set timeout=3
set default=0

menuentry "Mehmet Linux (kernel 7.4)" {
    linux  /boot/bzImage console=ttyS0 console=tty0
    initrd /boot/initramfs.cpio.gz
}
```

`console=ttyS0 console=tty0` sends kernel messages to serial **and** screen. The **last** one (`tty0`, the screen) becomes `/dev/console`, so your welcome text appears on screen.

### Step 16. Build the ISO

```bash
rm -rf "$P/build/iso_root"
mkdir -p "$P/build/iso_root/boot/grub"
cp "$P/build/bzImage"            "$P/build/iso_root/boot/"
cp "$P/build/initramfs.cpio.gz"  "$P/build/iso_root/boot/"
cp "$P/iso/boot/grub/grub.cfg"   "$P/build/iso_root/boot/grub/"
grub-mkrescue -o "$P/build/mehmet-linux.iso" "$P/build/iso_root"
ls -lh "$P/build/mehmet-linux.iso"
```

Windows path: `D:\github\linux-os\build\mehmet-linux.iso`.

### Step 17. Boot the ISO in QEMU

```bash
qemu-system-x86_64 -cdrom "$P/build/mehmet-linux.iso" -m 512M -nic none -no-reboot
```

GRUB menu → kernel → welcome message in the window.

---

### Part 6.8 – Boot in VMware

1. **Create a New Virtual Machine** → Typical.
2. **Installer disc image (iso)** → `D:\github\linux-os\build\mehmet-linux.iso`.
3. Guest OS: **Linux**, **Other Linux 6.x kernel 64-bit** (or the newest "Other Linux 64-bit").
4. Memory: 512 MB is enough.
5. **VM Settings → Options → Advanced → Firmware type: BIOS** (the ISO has BIOS GRUB only).
6. Power on → welcome message.

---

### Part 6.9 – Rebuild after changing `init.c`

```bash
KSRC=$(cat ~/tiny-linux/ksrc.txt); P=/mnt/d/github/linux-os
cd "$P"
gcc -static -O2 -o build/init applications/init/init.c
build/gen_init_cpio rootfs/initramfs.list | gzip -9 > build/initramfs.cpio.gz
cp build/initramfs.cpio.gz build/iso_root/boot/
grub-mkrescue -o build/mehmet-linux.iso build/iso_root
```

No kernel recompile needed unless you change kernel options.

**Another 7.x version later:**

```bash
bash scripts/download-kernel.sh 7.5
```

Then repeat Parts 4–7 (and Step 12 to rebuild `gen_init_cpio`). `init.c`, `initramfs.list` and `grub.cfg` stay the same.

## Checkpoint

Change the welcome text, rebuild (Part 9), boot in **QEMU and VMware**.

✅ **Phase 3 is done** when your message appears under your `-tiny` kernel.

**Next (Phase 4):** add **BusyBox** so `/init` starts a real shell with `ls`, `cat`, `ps` and more.

---

# Part 7 – Troubleshooting (every error seen so far)

**Method:** find the **first** step whose check failed and fix that step. Do not debug QEMU until the image checks pass.

## Files and paths

| Symptom | Cause | Fix |
|---|---|---|
| `nasm: unable to open input file 'bootloader/stage2.asm'` | File not saved or wrong name | `ls -l bootloader/`; recreate in Vim and save with `:wq` |
| `stat: cannot statx 'build/boot.bin'` | Assembled to `boot.bin` (project root) | Use `-o build/boot.bin` |
| QEMU: `Could not open 'build/phase2-disk.img'` | Image never built, or wrong folder | Build it; `pwd` → `/mnt/d/github/linux-os` |
| `bash: cd: null directory` | `$KSRC` not set in this terminal | `KSRC=$(cat ~/tiny-linux/ksrc.txt)` and `P=/mnt/d/github/linux-os` |
| `$'\r': command not found` | Script has Windows line endings | `sed -i 's/\r$//' scripts/download-kernel.sh` |
| Long command block "does nothing" | Silent `test` lines failed | Run commands one at a time and read each output |

## Booting (Phases 1–2)

| Symptom | Cause | Fix |
|---|---|---|
| `Boot failed: not a bootable disk` | Image's sector 0 has no `55 aa` | `od -An -tx1 -j 510 -N 2 build/<image>.img`; redo `dd`; check image name |
| Then `Booting from Floppy… DVD/CD… No bootable device` | SeaBIOS tried others after the disk failed | Fix the disk image (row above) |
| Tries iPXE / network boot | Old QEMU command | Add `-boot order=c,strict=on -nic none` |
| `SeaBIOS (version …-debian…)` | Normal BIOS banner | Nothing to fix |
| Old message still shows | Edited `.asm` but did not rebuild **and** `dd` | QEMU boots the `.img` — rebuild and rewrite it |
| `Hello from Mehmet Linux!` in Phase 2 | Booted `tiny-disk.img` | Boot `phase2-disk.img` |
| `Stage 1: disk read failed` | Read failed | Check `disk_packet`; rebuild image |
| Blank after `Booting from Hard Disk…` | Stage 2 wrong place / wrong ORG | Check `seek=1`, `[ORG 0x8000]`, `cmp` checks |
| Stage 2 is 514 bytes (2A/2B) | Left `dw 0xAA55` in Stage 2 | Delete it |
| `TIMES value is negative` | Code bigger than the padding size | Re-paste exact code |
| QEMU closes after 16-bit line | Crash in 16→32 switch | Check GDT, `jmp CODE_SEG:pm_start` |
| QEMU closes after green line | Crash in 32→64 switch | Check page tables, CR3/CR4/EFER, `10101111b` |
| Garbage / missing text in 2C | Only 1 sector loaded | Stage 1 `dw 8`, `dd count=8` |

Crash log:

```bash
qemu-system-x86_64 -drive file=build/phase2-disk.img,format=raw,if=ide -boot order=c,strict=on -nic none -no-reboot -d int,cpu_reset -D build/qemu.log
tail -n 40 build/qemu.log
```

## Linux kernel (Phase 3)

| Symptom | Cause | Fix |
|---|---|---|
| `VFS: Unable to mount root fs on unknown-block(0,0)` | No initramfs | Expected in Step 7. Later: add `-initrd`, or check the `initrd` line in `grub.cfg` |
| `ls: cannot access …/usr/gen_init_cpio` and `No rule to make target 'usr/gen_init_cpio'` | Kernel 7.4 does not provide the tool there | Compile it yourself (Step 12): `gcc -O2 -o "$P/build/gen_init_cpio" "$(find "$KSRC" -name gen_init_cpio.c \| head -n 1)"` |
| `initramfs.cpio.gz` is ~20 bytes | Archive is empty (tool failed) | Delete it, fix the tool, rebuild; check with `zcat … \| cpio -itv` |
| QEMU window stops at `Booting the kernel…` | `console=ttyS0` without `-nographic` | Add `-nographic`, or use `console=tty0` |
| `iPXE …` line in QEMU | Network-boot ROM, harmless | Add `-nic none` to hide it |
| `No working init found` | `/init` missing or not runnable | `file build/init` must say **statically linked**; check path in `initramfs.list` |
| `Attempted to kill init!` | `/init` exited | Keep the `for (;;) sleep(60);` loop |
| Kernel messages but no welcome text | Wrong console | `-nographic` → `console=ttyS0`; ISO → `tty0` last |
| `unable to open an initial console` | `/dev/console` missing | Check `nod /dev/console`; rebuild initramfs |
| `grub-mkrescue` / `xorriso` error | Packages missing | `sudo apt install -y grub-pc-bin grub-common xorriso mtools` |
| VMware "Operating System not found" | VM uses UEFI | Firmware type → **BIOS** |
| Kernel build very slow / odd errors | Source on `/mnt/d` | Keep source in `~/tiny-linux` |
| Kernel build error | Missing package | Read last lines, install package, run `make` again |

## Exiting QEMU

| Mode | How to exit |
|---|---|
| Window | Close the window |
| `-debugcon stdio` | `Ctrl+C` |
| `-nographic` | `Ctrl+A`, release, then `X` |
