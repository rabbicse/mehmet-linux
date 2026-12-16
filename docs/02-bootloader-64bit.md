# Lesson 2: Our own bootloader, from 16-bit to 64-bit

**Goal:** do what GRUB does before it starts Linux: load more code from the disk, then switch the CPU step by step from 16-bit real mode to 64-bit long mode.

**Sources:** [`stage1.asm`](../bootloader/lesson2/stage1.asm) (boot sector), [`stage2.asm`](../bootloader/lesson2/stage2.asm) (the mode switches), [`io16.asm`](../bootloader/lesson2/io16.asm) (print + serial, shared by both)

**Time:** about 1.5 hours. This is the hardest lesson; take it slowly.

**You need from lesson 1:** boot sector, `0x7C00`, real mode, `int 0x13`-style BIOS calls, I/O port `0x3F8`.

---

## Concepts

### 1. Why two stages?

Switching to 64-bit needs more code than fits in 512 bytes. So the work is split, the same way GRUB and every other BIOS bootloader do it:

- **Stage 1** = the boot sector. Its only job: load stage 2 from the next sectors of the disk, then jump to it.
- **Stage 2** = as big as we need (here 4 KiB = 8 sectors). It does the real work.

```
 Disk image build/lesson2.img
 ┌──────────┬──────────────────────────────────┬──────────────┐
 │ sector 0 │ sectors 1 … 8                    │ zero padding │
 │ stage 1  │ stage 2 (4 KiB)                  │ up to 1 MiB  │
 └──────────┴──────────────────────────────────┴──────────────┘
      │ the BIOS loads it to 0x7C00
      └── stage 1 asks the BIOS (int 0x13) to load stage 2 to 0x7E00
```

(The BIOS disk function counts sectors from **1**, so in the code stage 2 starts at "sector 2". Same place, different counting.)

### 2. The three CPU modes

| Mode | Registers | Memory | How you get there |
|------|-----------|--------|-------------------|
| **Real mode** (16-bit) | `ax` | 1 MiB | power on |
| **Protected mode** (32-bit) | `eax` | 4 GiB | load a GDT, set bit **PE** in register `CR0` |
| **Long mode** (64-bit) | `rax` | 256 TiB | page tables + `CR4.PAE` + `EFER.LME` + `CR0.PG` |

The hardware does not let you skip protected mode. Linux's own startup code, and GRUB, climb the same ladder.

### 3. Control registers: the CPU's settings switches

The CPU has special registers whose **bits** are on/off switches for features. We flip these:

| Register | Bit | Name | Meaning when set to 1 |
|----------|-----|------|------------------------|
| `CR0` | 0 | PE | Protection Enable: protected mode on |
| `CR0` | 31 | PG | Paging on (with LME → long mode becomes active) |
| `CR3` | – | – | Not a switch: holds the address of the page tables |
| `CR4` | 5 | PAE | Physical Address Extension: 64-bit-wide page table entries |
| `EFER` | 8 | LME | Long Mode Enable. EFER is an **MSR** (model-specific register), read/written with `rdmsr`/`wrmsr` |

Setting a bit uses OR: `or eax, 1 << 31` sets bit 31 and leaves the others alone.

### 4. The GDT: a table the CPU insists on

In protected mode, segment registers (`cs`, `ds`, …) no longer hold addresses. They hold a **selector**: the byte offset of an entry in the **GDT** (Global Descriptor Table). Each 8-byte entry describes a segment: start, size, and whether it holds code or data, 32-bit or 64-bit.

Modern systems make every segment cover all memory (a "flat" model), so segments do nothing useful, but the CPU still requires the table. Ours has 4 entries:

| Selector | Entry | Used in |
|----------|-------|---------|
| `0x00` | null (required by the CPU) | – |
| `0x08` | 32-bit code, 4 GiB | protected mode |
| `0x10` | data, 4 GiB | both modes |
| `0x18` | 64-bit code (the **L** bit is set) | long mode |

### 5. Paging: why long mode needs page tables

In 64-bit mode every address the program uses is a **virtual address**. The CPU translates it to a **physical address** (a real RAM location) using **page tables** set up by the OS. This is how every process later gets its own private memory.

There are 4 levels of tables. With 2 MiB "huge" pages we can stop after 3:

```
 virtual address ──► PML4[0] ──► PDPT[0] ──► PD[n] ──► physical 2 MiB page n
                    at 0x1000   at 0x2000   at 0x3000
```

We build an **identity map**: virtual address X = physical address X, for the first 1 GiB (512 entries × 2 MiB). That way our code keeps running at the same addresses after paging is switched on.

Each entry is the address of the next table (or page) plus flag bits in the low bits: `0x3` = present + writable, `0x83` = present + writable + huge page.

### 6. Memory map while stage 2 runs

```
 0x00000000  ┌──────────────────────────────┐
             │ Interrupt table, BIOS data   │
 0x00001000  ├──────────────────────────────┤
             │ Page tables: PML4/PDPT/PD    │  built by stage 2
 0x00004000  ├──────────────────────────────┤
             │ free                         │
 0x00007C00  ├──────────────────────────────┤
             │ Stage 1 (512 B)              │  ← BIOS jumps here
 0x00007E00  ├──────────────────────────────┤
             │ Stage 2 (4 KiB)              │  ← stage 1 jumps here
             ├──────────────────────────────┤
             │ free … stack grows down ↓    │
 0x00090000  ├──────────────────────────────┤  ← stack top in stage 2
             │ BIOS data                    │
 0x000B8000  ├──────────────────────────────┤
             │ VGA text screen 80×25        │  write here = text on screen
 0x00100000  └──────────────────────────────┘  1 MiB
```

---

## Steps

### Step 1: Read stage 1

**Do:** open [`stage1.asm`](../bootloader/lesson2/stage1.asm).

**What happened:** it starts exactly like lesson 1 (segments = 0, stack at `0x7C00`), then:

| Code | What it does |
|------|--------------|
| `mov [boot_drive], dl` | The BIOS puts the boot disk's number in `dl`. Save it: we need it to read more sectors |
| `mov ah, 0x02` … `int 0x13` | BIOS disk service "read sectors": 8 sectors (`al`), starting at sector 2 (`cl`), cylinder 0 head 0, into memory `es:bx` = `0000:7E00` |
| `jnc .ok` | The BIOS sets the **carry flag** on error. No carry = success |
| `dec di` / `jnz .read` | Retry up to 3 times (real disks sometimes fail the first read) |
| `jmp 0x0000:STAGE2_ADDR` | Jump to the first byte of stage 2 |

### Step 2: Read stage 2, block by block

**Do:** open [`stage2.asm`](../bootloader/lesson2/stage2.asm). It follows this path; each box is one block of code:

```mermaid
flowchart TB
    R(["16-bit real mode<br/>stage 2 starts at 0x7E00"])
    R --> S1["① Enable A20 via port 0x92<br/>unlocks memory above 1 MiB"]
    S1 --> S2["② cli · lgdt (load the GDT)<br/>③ set CR0.PE = 1<br/>④ far jump to selector 0x08"]
    S2 --> P(["32-bit protected mode"])
    P --> S3["⑤ CPUID: does this CPU support 64-bit?"]
    S3 --> S4["⑥ build page tables at 0x1000<br/>identity map of 1 GiB"]
    S4 --> S5["⑦ CR3 = 0x1000<br/>⑧ CR4.PAE = 1<br/>⑨ EFER.LME = 1<br/>⑩ CR0.PG = 1<br/>⑪ far jump to selector 0x18"]
    S5 --> L(["64-bit long mode<br/>write to VGA memory 0xB8000"])
    style R fill:#fde68a
    style P fill:#bfdbfe
    style L fill:#bbf7d0
```

**What happened**, step by step:

1. **A20.** For compatibility with the 8086, address line 20 is switched off at boot, so memory "wraps around" at 1 MiB. Setting bit 1 of port `0x92` switches it on. (Bit 0 of the same port resets the PC, so we make sure it stays 0.)
2. **`cli`** turns off interrupts. The BIOS's interrupt handlers are 16-bit code; one arriving in 32-bit mode would crash. **`lgdt`** tells the CPU where our GDT is.
3. **`CR0.PE = 1`**: the CPU is now in protected mode… almost.
4. **Far jump** `jmp CODE32_SEG:pm_entry`: loads `cs` with selector `0x08`, so the CPU starts decoding instructions as 32-bit. After `BITS 32`, the code loads the data selector `0x10` into all other segment registers and moves the stack to `0x90000`.
5. **CPUID** asks the CPU about itself. Function `0x80000001`, bit 29 of `edx` = "long mode supported". If not, we print an error and stop.
6. **Page tables.** `rep stosd` fills 3 × 4 KiB with zeros. Then: PML4[0] → PDPT, PDPT[0] → PD, and a loop writes 512 PD entries, each pointing to the next 2 MiB.
7. **`CR3 = 0x1000`**: where the tables are.
8. **`CR4.PAE = 1`**: use 64-bit page table entries.
9. **`EFER.LME = 1`** with `rdmsr`/`wrmsr` on MSR `0xC0000080`.
10. **`CR0.PG = 1`**: paging on. Because LME is set, long mode is now active.
11. **Far jump** to selector `0x18`, the 64-bit code segment. After `BITS 64`, the code uses 64-bit registers (`rsp`, `rdi`).

In 64-bit mode the BIOS functions no longer work, so we draw on screen directly: the VGA text screen is memory at **`0xB8000`**, 80×25 cells, each cell = 2 bytes (character, colour). For example `0x1F` = white on blue. We also read the CPU vendor name with CPUID function 0 and print it.

### Step 3: Build

**Do:**

```
make build/lesson2.img
```

**You should see:** `OK: build/lesson2.img built`

**What happened:** nasm built `stage1.bin` (512 bytes) and `stage2.bin` (4096 bytes). `cat` glued them together and `truncate` padded the file to 1 MiB so it looks like a small disk. Check:

```
ls -l build/stage1.bin build/stage2.bin build/lesson2.img
```

```
512 build/stage1.bin
4096 build/stage2.bin
1048576 build/lesson2.img
```

### Step 4: Boot it

**Do:**

```
make lesson2
```

**You should see:** the terminal shows every step as it happens:

```
[stage1] Mehmet Linux boot sector running
[stage1] stage 2 loaded at 0x7E00, jumping
[stage2] running at 0x7E00 (16-bit real mode)
[stage2] A20 line enabled
[stage2] loading GDT, switching to 32-bit protected mode
[stage2] 32-bit protected mode OK, CPU supports 64-bit
[stage2] page tables built (1 GiB identity map), enabling long mode
MEHMET LINUX - Learning Edition 0.1
[stage2] CPU is now in 64-bit long mode
[stage2] path: 16-bit real -> 32-bit protected -> 64-bit long
[stage2] CPU vendor (CPUID): AuthenticAMD
[stage2] Next: load a real Linux kernel. Halting.
```

…and the QEMU window turns blue, with the same text drawn by our 64-bit code. The vendor is `AuthenticAMD` even on an Intel PC: QEMU's default *virtual* CPU says it is an AMD. (With KVM, `-accel kvm`, the guest sees your real CPU.)

**What happened:** each line was printed by a different CPU mode. Lines with `[stage1]` and the first `[stage2]` lines are 16-bit code, the "protected mode OK" line is 32-bit code, and the rest is 64-bit code.

**If it goes wrong:** if the output stops after a line, the *next* step failed. For example, stopping after "loading GDT" means the far jump into 32-bit failed (usually a wrong GDT entry).

Alternative without a window:

```
make lesson2-term
```

Exit with `Ctrl+A`, then `X`.

### Step 5: Look inside the CPU (optional)

**Do:** while `make lesson2` is running, in the QEMU window choose **View → compatmonitor0** and type:

```
info registers
```

**You should see:** among many lines, `CR0=80000011`, `CR4=00000020`, `EFER=0000000000000500`.

**What happened:** decode them with the table from concept 3: `CR0` has bit 31 (PG) and bit 0 (PE). `CR4` has bit 5 (PAE). `EFER` has bit 8 (LME) and bit 10 (LMA, "long mode **active**", set by the CPU itself).

### Step 6: Test it

```
make test
```

The second line is `PASS: "CPU is now in 64-bit long mode"`.

---

## Checkpoint

<details><summary>1. Why can't stage 2 use <code>int 0x10</code> to print after the switch?</summary>

BIOS functions are 16-bit real-mode code. In 32/64-bit mode we must talk to hardware ourselves: serial port `0x3F8`, VGA memory `0xB8000`.
</details>

<details><summary>2. Why the far jumps after setting CR0.PE and CR0.PG?</summary>

Changing CR0 does not change how the CPU decodes the *current* code. Only loading `cs` with a new selector does, and only a far jump (or similar) loads `cs`.
</details>

<details><summary>3. Why identity-map the memory?</summary>

The instruction right after `mov cr0, eax` is fetched through the new page tables. If virtual ≠ physical, the CPU would fetch from the wrong place and crash.
</details>

<details><summary>4. What does <code>0x83</code> in a page directory entry mean?</summary>

`0x80` = huge page (2 MiB), `0x02` = writable, `0x01` = present.
</details>

## Exercises

1. In `stage2.asm`, change the colour `0x1F20` to `0x4F20`. What colour is the background now?
2. Change `STAGE2_SECTORS` to `1` in `stage1.asm` only. Why does the boot fail? (Hint: where is the 64-bit code in the file?)
3. Remove the line `or eax, 1 << 31` (paging). What happens at the far jump to 64-bit? Is it still long mode?
4. Print the value of the `CR0` register on screen in hexadecimal. (Hard.)

**Next:** [Lesson 3: a real Linux kernel](03-linux-kernel.md). Now you know what GRUB does for Linux before the kernel's first instruction.
