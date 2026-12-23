# Lesson 1: The boot sector

**Goal:** write the very first code a PC runs from a disk (512 bytes) and make it print a message on the screen and on the serial port.

**Source:** [`bootloader/lesson1/boot.asm`](../bootloader/lesson1/boot.asm) (about 80 lines, every line commented)

**Time:** about 45 minutes.

---

## Concepts

### 1. What happens when you press the power button

A CPU can only run instructions that are already in memory. Right after power-on, RAM is empty, so who loads the first program? The answer is a chain of steps, each one loading the next:

```mermaid
sequenceDiagram
    participant CPU
    participant BIOS as BIOS (firmware chip)
    participant Disk
    participant Ours as Our boot sector
    CPU->>BIOS: reset: start running at address 0xFFFFFFF0 (the firmware chip)
    BIOS->>BIOS: POST: test RAM, find keyboard, screen, disks
    BIOS->>Disk: read sector 0 (the first 512 bytes)
    Disk-->>BIOS: 512 bytes
    BIOS->>BIOS: are the last 2 bytes 55 AA ?
    BIOS->>Ours: copy them to memory address 0x7C00, jump there
    Ours->>BIOS: int 0x10: "please draw this character"
    Ours->>CPU: out 0x3F8: send a byte to the serial chip
    Ours->>CPU: hlt: sleep forever
```

- **BIOS** (Basic Input/Output System) is the program stored in a chip on the motherboard. It is the only code that exists at power-on. (Newer PCs use **UEFI**, its successor. QEMU uses a BIOS called SeaBIOS.)
- A disk is divided into **sectors** of 512 bytes. The BIOS reads only **sector 0** and hopes it contains a program. That sector is called the **boot sector**, or **MBR** (Master Boot Record).
- The BIOS checks a **signature**: bytes 510 and 511 must be `55 AA`. Without it, the disk is "not bootable". This stops the BIOS from running random data.
- The BIOS always copies the boot sector to address **`0x7C00`** and jumps there. This number dates from the IBM PC of 1981 and has never changed.

### 2. Real mode: the CPU pretends it is from 1978

Your 64-bit CPU wakes up in **real mode**, behaving like an Intel 8086 from 1978, so that ancient software still works:

| | Real mode (now) | Long mode (lesson 2) |
|-|-----------------|----------------------|
| Register size | 16 bits (`ax`, `bx`, …) | 64 bits (`rax`, `rbx`, …) |
| Memory you can reach | 1 MiB | 256 TiB |
| Protection | none: any code can touch anything | yes |
| BIOS functions (`int 0x10` etc.) | work | do not work |

Memory addresses in real mode are made of two 16-bit numbers: **segment × 16 + offset**. For example `0x0000:0x7C00` = 0×16 + 0x7C00 = `0x7C00`. We set all segments to 0 so that address = offset, which keeps things simple.

### 3. Two ways to talk to hardware

Our code prints each character in two different ways, on purpose:

| Way | How | Example in our code |
|-----|-----|---------------------|
| **Ask the BIOS** (a software interrupt) | put arguments in registers, run `int <number>` | `int 0x10` with `ah=0x0E` draws one character |
| **Talk to the chip directly** (I/O ports) | `out port, value` / `in value, port` | `out 0x3F8, al` sends a byte through the serial chip |

The serial chip is a **16550 UART** at **I/O port `0x3F8`**. In lesson 3 the Linux kernel's driver talks to the *same chip* through the *same port*.

### 4. Assembly in 60 seconds

An assembly line is one CPU instruction: `instruction destination, source`.

| Line | Meaning |
|------|---------|
| `mov ax, 5` | ax = 5 |
| `xor ax, ax` | ax = ax XOR ax = 0 (a short way to write zero) |
| `call print` / `ret` | call a function / return from it |
| `lodsb` | al = the byte at address `si`, then si = si + 1 |
| `test al, al` + `jz .done` | if al == 0, jump to `.done` |
| `int 0x10` | call BIOS function number 0x10 |
| `hlt` | stop the CPU until an interrupt arrives |
| `db 'text'` | not an instruction: put these bytes here |

---

## Steps

### Step 1: Read the code

**Do:** open [`bootloader/lesson1/boot.asm`](../bootloader/lesson1/boot.asm) in an editor and follow along with this table.

**What happened:** here is what each block does, from top to bottom:

| Block | Lines | What it does |
|-------|-------|--------------|
| Header | `BITS 16`, `ORG 0x7C00` | Tell nasm: make 16-bit code, and calculate addresses as if the code starts at `0x7C00` (because the BIOS will put it there) |
| `start:` | `cli` … `jmp 0x0000:main` | Set up the CPU: all segments = 0, stack starts just below our code (`sp = 0x7C00`, it grows *down*). The far jump makes sure `cs` = 0 too, because some BIOSes jump to `07C0:0000` instead (same address, different segment) |
| `main:` | `call serial_init`, `mov si, msg`, `call print` | Prepare the serial chip, point `si` at the message, print it |
| `.halt:` | `cli`, `hlt`, `jmp .halt` | There is nothing to return to, so sleep forever |
| `print:` | `lodsb` … `jmp print` | Loop: take the next byte; if it is 0, stop. Otherwise ask the BIOS to draw it (`int 0x10`) **and** send it to the serial port |
| `serial_init:` | `out` to `0x3F9`, `0x3FB`, `0x3F8` | Program the UART chip: no interrupts, speed 115200 baud, 8 data bits, no parity, 1 stop bit ("8N1") |
| `serial_putc:` | `in al, dx` loop, then `out dx, al` | Wait until the chip says "transmitter empty" (bit 5 of port `0x3FD`), then give it the byte |
| `msg:` | `db '...', 13, 10, 0` | The text. `13, 10` = carriage return + line feed (new line). `0` = end of string |
| Padding | `times 510-($-$$) db 0` | Fill with zeros up to byte 510. `$` = current position, `$$` = start |
| Signature | `dw 0xAA55` | The last 2 bytes. x86 is **little-endian** (low byte first), so `0xAA55` is stored as `55 AA` |

### Step 2: Build it

**Do:**

```
make build/lesson1.img
```

**You should see:**

```
nasm -f bin bootloader/lesson1/boot.asm -o build/lesson1.img
OK: build/lesson1.img is exactly 512 bytes
```

**What happened:** `nasm -f bin` turned the text into raw machine code: no file headers, just the bytes the CPU will run. The Makefile then checks that the size is exactly 512, one sector.

**If it goes wrong:** if you changed the message and it became too long, nasm says `TIMES value is negative`: your code no longer fits in 510 bytes.

### Step 3: Look at the raw bytes

**Do:**

```
xxd build/lesson1.img | head -3
```

```
xxd build/lesson1.img | tail -2
```

**You should see:**

```
00000000: fa31 c08e d88e c08e d0bc 007c fbfc ea13  .1.........|....
...
000001e0: 0000 0000 0000 0000 0000 0000 0000 0000  ................
000001f0: 0000 0000 0000 0000 0000 0000 0000 55aa  ..............U.
```

**What happened:** `xxd` prints a file as hexadecimal bytes. The first byte `fa` is the instruction `cli`, and `31 c0` is `xor ax, ax`. The last two bytes are `55 aa`, the boot signature. Now see the same bytes as instructions:

```
make disasm
```

```
00007C00  FA                cli
00007C01  31C0              xor ax,ax
00007C03  8ED8              mov ds,ax
...
```

That is a **disassembler**: it turns bytes back into assembly. Notice the addresses start at `7C00`, because of `ORG 0x7C00`.

### Step 4: Boot it

**Do:**

```
make lesson1
```

**You should see:** a QEMU window *and* the same text in your terminal:

```
Hello from Mehmet Linux!
CPU started in 16-bit real mode at 0x7C00.
```

**What happened:** QEMU started a virtual PC with `build/lesson1.img` as its disk (`-drive format=raw,file=build/lesson1.img`). SeaBIOS ran, read sector 0, found `55 AA`, copied our 512 bytes to `0x7C00` and jumped to our first byte. Our code drew the text with the BIOS (window) and with the UART (terminal, because of `-serial stdio`).

Close the QEMU window to stop it.

**If it goes wrong:** `Could not initialize SDL` / no window → use the terminal version: `qemu-system-x86_64 -drive format=raw,file=build/lesson1.img -nographic` (exit with `Ctrl+A`, then `X`).

### Step 5: Test it automatically

**Do:**

```
make test
```

**You should see:** `PASS: "Hello from Mehmet Linux!"` as the first line.

---

## Checkpoint

<details><summary>1. Why exactly 512 bytes?</summary>

That is the size of one disk sector, and the BIOS reads only sector 0.
</details>

<details><summary>2. Why <code>ORG 0x7C00</code>?</summary>

The BIOS always loads the boot sector at address 0x7C00. nasm must know this to calculate the right address of `msg` and the labels.
</details>

<details><summary>3. Our code writes <code>dw 0xAA55</code>, but the file ends in <code>55 aa</code>. Why reversed?</summary>

x86 is little-endian: a 16-bit number is stored low byte first.
</details>

<details><summary>4. Why does the code end with <code>hlt</code> in a loop instead of returning?</summary>

There is nothing to return to: the BIOS jumped to us and does not expect us back. `hlt` sleeps; the `jmp` catches the case where an interrupt wakes the CPU.
</details>

## Exercises

1. Change the message text and run `make lesson1` again.
2. Delete the line `dw 0xAA55`, rebuild and boot. What does the BIOS say? Why?
3. Change `mov bx, 0x0007` to `mov bx, 0x000A`. What changes on screen? (The low byte is a colour.)
4. Add a third line to the message. How many bytes can you add before nasm complains?

**Next:** [Lesson 2: our own bootloader, from 16-bit to 64-bit](02-bootloader-64bit.md)
