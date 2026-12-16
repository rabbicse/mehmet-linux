# Lesson 1: The boot sector

**Goal:** write the very first code a PC runs from disk, 512 bytes, and make it print a message.

**Source:** [`bootloader/lesson1/boot.asm`](../bootloader/lesson1/boot.asm)

## Concepts

```mermaid
sequenceDiagram
    participant CPU
    participant BIOS as BIOS (firmware ROM)
    participant Disk
    participant Ours as Our boot sector
    CPU->>BIOS: reset: start at 0xFFFFFFF0
    BIOS->>BIOS: POST (test RAM, devices)
    BIOS->>Disk: read sector 0 (512 bytes)
    Disk-->>BIOS: bytes
    BIOS->>BIOS: last 2 bytes = 55 AA ?
    BIOS->>Ours: copy to 0x7C00, jump, DL = drive number
    Ours->>BIOS: int 0x10 (print char)
    Ours->>CPU: out 0x3F8 (serial port)
    Ours->>CPU: hlt
```

- **Real mode:** 16-bit registers, addresses are `segment × 16 + offset`, at most 1 MiB.
- **`0x7C00`:** where every PC BIOS puts the boot sector. `ORG 0x7C00` tells nasm to calculate addresses from there.
- **`0xAA55` signature:** without the bytes `55 AA` at offset 510, the BIOS refuses to boot the disk.
- **BIOS interrupt `int 0x10`:** a firmware function to draw a character. Convenient, but only available in real mode.
- **I/O ports:** `in`/`out` instructions talk to hardware chips directly. Port `0x3F8` is the COM1 serial chip (a 16550 UART). Lesson 3's Linux driver talks to the same chip.

## Steps

### 1. Read the source
Open `bootloader/lesson1/boot.asm`. Every line has a comment.

### 2. Build

```
make build/lesson1.img
```

Expected: `OK: build/lesson1.img is exactly 512 bytes`

### 3. Look at the raw bytes

```
xxd build/lesson1.img | tail -3
```

The final bytes are `55aa`: the boot signature.

### 4. Boot it

```
make lesson1
```

Expected, in the QEMU window and in the terminal:

```
Hello from Mehmet Linux!
CPU started in 16-bit real mode at 0x7C00.
```

Close the QEMU window to stop.

### 5. Verify automatically

```
make test
```

## Exercises

1. Change the message text, then run `make lesson1` again.
2. Remove the line `dw 0xAA55`, rebuild, and boot. What does the BIOS say?
3. Change `mov bx, 0x0007` to `mov bx, 0x000A`. What changes on screen?
