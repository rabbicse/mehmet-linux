# Lesson 2: Our own bootloader, from 16-bit to 64-bit

**Goal:** do what GRUB does before it starts Linux: load more code from disk and switch the CPU all the way into 64-bit long mode.

**Sources:** [`stage1.asm`](../bootloader/lesson2/stage1.asm), [`stage2.asm`](../bootloader/lesson2/stage2.asm), [`io16.asm`](../bootloader/lesson2/io16.asm)

## Why two stages?

512 bytes is too small for real work. So stage 1 (the boot sector) only loads stage 2 from the next disk sectors and jumps to it. GRUB, Windows and every other BIOS bootloader use this design.

```
 Disk image (build/lesson2.img)
 ┌──────────┬──────────────────────────────────┬──────────────┐
 │ sector 1 │ sectors 2 … 9                    │ zero padding │
 │ stage 1  │ stage 2 (4 KiB)                  │ up to 1 MiB  │
 └──────────┴──────────────────────────────────┴──────────────┘
      │ BIOS loads to 0x7C00
      └── stage 1 calls BIOS int 0x13 → loads stage 2 to 0x7E00
```

## The climb to 64-bit

```mermaid
flowchart TB
    R(["16-bit real mode<br/>stage 2 starts here"])
    R --> S1["1. Enable A20 via port 0x92<br/>unlocks memory above 1 MiB"]
    S1 --> S2["2. lgdt: load Global Descriptor Table<br/>3. set CR0.PE = 1<br/>4. far jump to 32-bit code segment"]
    S2 --> P(["32-bit protected mode"])
    P --> S3["5. CPUID: does this CPU support 64-bit?"]
    S3 --> S4["6. build page tables at 0x1000<br/>PML4 → PDPT → PD = 512 × 2 MiB = 1 GiB"]
    S4 --> S5["7. CR3 = page table address<br/>8. CR4.PAE = 1<br/>9. EFER.LME = 1 via MSR 0xC0000080<br/>10. CR0.PG = 1<br/>11. far jump to 64-bit code segment"]
    S5 --> L(["64-bit long mode<br/>write to VGA 0xB8000, read CPUID vendor"])
    style R fill:#fde68a
    style P fill:#bfdbfe
    style L fill:#bbf7d0
```

### Key structures

**GDT (Global Descriptor Table):** a table of memory "segments". In modern systems they all cover all memory (a "flat" model), but the CPU still requires the table. Ours has 4 entries:

| Selector | Entry | Used in |
|----------|-------|---------|
| `0x00` | null (required) | — |
| `0x08` | 32-bit code | protected mode |
| `0x10` | data | both modes |
| `0x18` | 64-bit code (L bit set) | long mode |

**Page tables:** in 64-bit mode every memory address is translated through 4 levels of tables. We build an *identity map*, where virtual address X = physical address X, for the first 1 GiB using 2 MiB pages:

```
 virtual address ──► PML4[0] ──► PDPT[0] ──► PD[n] ──► physical 2 MiB page n
                    (0x1000)    (0x2000)    (0x3000)
```

## Steps

### 1. Build

```
make build/lesson2.img
```

### 2. Boot in a window

```
make lesson2
```

The terminal shows every step; the QEMU window shows the 64-bit screen:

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
...
```

### 3. Or boot inside the terminal

```
make lesson2-term
```

Exit with `Ctrl+A`, then `X`.

### 4. Watch the CPU change mode (optional, advanced)

Open the QEMU monitor from the window menu: **View → compatmonitor0**, then type `info registers`. Look at `CR0`, `CR4` and `EFER`: bits PE, PG, PAE and LME are all set.

## Exercises

1. In `stage2.asm`, change the colour `0x1F` to `0x4F`. What colour is the background now?
2. Change `STAGE2_SECTORS` to `1` in `stage1.asm` only. Why does the boot fail?
3. Remove the `or eax, 1 << 31` line (paging). What happens at the far jump?
