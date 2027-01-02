# Mehmet Linux

<p align="center"><img src="docs/images/menu.png" alt="The graphical boot menu of Mehmet Linux" width="640"></p>

**Learn how a computer boots, from the first CPU instruction to a running 64-bit Linux system, by building every piece yourself.**

Mehmet Linux is an educational operating-system project. You write a boot sector in assembly, then your own bootloader that switches the CPU into 64-bit mode. After that you compile a real Linux kernel from a near-empty configuration, write the first program Linux runs (`/init`), package everything into a bootable ISO, and boot it live from RAM, and install it from there onto a hard disk, like Ubuntu. Later stages cover BusyBox, device drivers, ARM64 and running on real hardware.

**Who it is for:** students (for example, final-year or graduate computer-science students) who know basic C and the Linux terminal, but no OS internals. Every step says what to type, what you should see, and what just happened inside the computer.

Everything runs in the **QEMU** emulator, so your computer's own bootloader is never touched.

```
make help      # list every command
make test      # build and boot every lesson automatically: PASS / FAIL
```

---

## What it looks like

<table>
<tr>
<td width="50%" align="center" valign="top"><img src="docs/images/menu.png" alt="The boot menu of the live ISO"><br><sub>The boot menu of the live ISO</sub></td>
<td width="50%" align="center" valign="top"><img src="docs/images/shell.png" alt="The prompt, written in C"><br><sub>The prompt, written in C</sub></td>
</tr>
</table>

## 1. The big picture: what happens when a computer starts

```mermaid
flowchart LR
    A["⚡ Power on"] --> B["CPU reset<br/>16-bit real mode<br/>runs firmware ROM"]
    B --> C["BIOS / UEFI<br/>tests hardware (POST)<br/>finds a boot disk"]
    C --> D["Boot sector<br/>512 bytes at 0x7C00"]
    D --> E["Bootloader<br/>16 → 32 → 64-bit<br/>loads kernel + initramfs"]
    E --> F["Linux kernel<br/>memory, CPU, drivers,<br/>filesystems"]
    F --> G["/init (PID 1)<br/>first user program"]
    G --> H["Shell, services,<br/>applications"]

    style D fill:#fde68a,stroke:#92400e
    style E fill:#fde68a,stroke:#92400e
    style F fill:#bfdbfe,stroke:#1e40af
    style G fill:#bbf7d0,stroke:#166534
```

Every box is a lesson in this repo. **Yellow** = code we write in assembly, **blue** = the Linux kernel we configure and compile, **green** = our userspace program in C.

## 2. CPU modes: why we climb 16 → 32 → 64-bit

An x86-64 CPU always wakes up pretending to be a 1978 Intel 8086. Each step up unlocks more memory and more protection. The hardware does not allow skipping a step.

```mermaid
stateDiagram-v2
    direction LR
    Real: 16-bit Real Mode<br/>1 MiB memory<br/>BIOS services work
    Prot: 32-bit Protected Mode<br/>4 GiB memory<br/>segments via GDT
    Long: 64-bit Long Mode<br/>256 TiB virtual memory<br/>paging required
    [*] --> Real: power on
    Real --> Prot: enable A20<br/>load GDT<br/>set CR0.PE
    Prot --> Long: build page tables<br/>set CR4.PAE, EFER.LME<br/>set CR0.PG
```

Lesson 2 performs exactly these steps. GRUB and Linux do the same.

## 3. Memory map during boot (first 1 MiB)

```
 Address          What lives there
 0x00000000  ┌──────────────────────────────┐
             │ Interrupt vector table, BIOS │
 0x00001000  ├──────────────────────────────┤
             │ Page tables (lesson 2)       │  PML4 / PDPT / PD
 0x00004000  ├──────────────────────────────┤
             │ free                          │
 0x00007C00  ├──────────────────────────────┤
             │ Boot sector, stage 1 (512 B) │  ← BIOS jumps here
 0x00007E00  ├──────────────────────────────┤
             │ Stage 2 (4 KiB)              │
             ├──────────────────────────────┤
             │ free … stack grows down ↓    │
 0x00090000  ├──────────────────────────────┤  ← stack top in stage 2
             │ BIOS data                    │
 0x000B8000  ├──────────────────────────────┤
             │ VGA text screen 80×25        │  write here = text on screen
 0x000C0000  ├──────────────────────────────┤
             │ Video BIOS, BIOS ROM         │
 0x00100000  └──────────────────────────────┘  1 MiB: Linux kernel loads above
```

## 4. Lessons

Do them **in order**: each lesson uses what the previous one taught. Start with [Lesson 0](docs/00-setup.md), which also explains how the lessons are organised. Unknown word? See the [glossary](docs/GLOSSARY.md).

| # | Lesson | You build | You learn | Run it | Time | Status |
|---|--------|-----------|-----------|--------|------|--------|
| 0 | [Setup](docs/00-setup.md) | Tools installed | Host vs. emulator, serial console | `make help` | 15 min | ✅ |
| 1 | [Boot sector](docs/01-boot-sector.md) | 512-byte program | BIOS, real mode, I/O ports | `make lesson1` | 45 min | ✅ |
| 2 | [Own bootloader → 64-bit](docs/02-bootloader-64bit.md) | Two-stage loader | Disk reads, GDT, paging, long mode | `make lesson2` | 1.5 h | ✅ |
| 3 | [Linux kernel + init](docs/03-linux-kernel.md) | Kernel, `/init` shell, Hello World, ISO | Kconfig, initramfs, PID 1, fork/exec, reboot/ACPI, GRUB | `make lesson3` | 2 h | ✅ |
| 4 | [Install from the live ISO onto a hard disk](docs/04-install-disk.md) | `install` command, installed system, splash, live USB | MBR, partitions, ext4, GRUB stages, root on disk, persistence | `make install-run` | 2 h | ✅ |
| 5 | BusyBox userspace | Shell + tools | Root filesystem, `/etc`, mounts | — | | next |
| 6 | Kernel driver | Character device | Modules, `/dev`, ioctl | — | | planned |
| 7 | ARM64 | Cross-compiled system | Toolchains, other CPUs | — | | planned |
| 8 | Device Tree | `.dts` for a board | Describing hardware | — | | planned |
| 9 | Board bring-up | Boot on real hardware | Firmware, memory maps, UART | — | | planned |
| 10 | Mehmet Linux 1.0 | A distribution | Packaging, init system, updates | — | | planned |

**Want to write it all yourself?** [Tiny Linux](../tiny-linux/README.md) is one guide where you create every file of a smaller version with vim, from a boot sector to an installed system.

Every lesson has the same shape: **Goal → Concepts → numbered Steps** (each with *Do / You should see / What happened / If it goes wrong*) **→ Checkpoint questions** (answers hidden) **→ Exercises**.

## 5. Quick start

On Ubuntu 26.04, from this folder (`distros/mehmet-linux` in the repository):

```
sudo apt install -y build-essential nasm qemu-system-x86 grub-common grub-pc-bin xorriso mtools bc bison flex libssl-dev libelf-dev dwarves cpio curl python3-pil
```

```
make test
```

Expected:

```
PASS: "Hello from Mehmet Linux!"
PASS: "CPU is now in 64-bit long mode"
SKIP: lesson 3 (run 'make iso' first)
SKIP: lesson 4 install (run 'make iso' first)
```

Then build Linux. This downloads ~150 MB once and compiles for a few minutes:

```
make iso
```

```
make lesson3
```

Install it: boot the ISO together with an empty disk, then type `install vda` in Mehmet Linux:

```
make install-run
```

Then boot the installed disk alone, with no ISO:

```
make hdd-run
```

## 6. Project design

See **[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)** for the repository layout, build pipeline and design rules.

```mermaid
flowchart TB
    subgraph SRC["Source (in git)"]
        BL["bootloader/<br/>assembly"]
        KC["kernel/mehmet.config<br/>our kernel options"]
        APP["applications/init/<br/>C program"]
        RL["rootfs/initramfs.list<br/>file list"]
        GC["iso/grub.cfg + iso/theme/<br/>boot menu + splash"]
    end
    subgraph EXT["Downloaded (not in git)"]
        LS["sources/linux-7.3.9"]
    end
    subgraph OUT["build/ (generated, not in git)"]
        IMG["lesson1.img<br/>lesson2.img"]
        BZ["kernel/…/bzImage"]
        INIT["init"]
        RD["initramfs.cpio.gz"]
        ISO["mehmet-linux.iso<br/>(live CD / USB)"]
        RI["isoroot/mehmet/rootfs.img<br/>(system to install)"]
    end
    BL -- nasm --> IMG
    LS -- "make tinyconfig" --> BZ
    KC -- "merge_config.sh" --> BZ
    APP -- "gcc -static" --> INIT
    INIT --> RD
    RL -- gen_init_cpio --> RD
    BZ --> ISO
    RD --> ISO
    GC -- grub-mkrescue --> ISO
    BZ --> RI
    INIT --> RI
    RI -- "inside" --> ISO
    IMG --> Q(["QEMU / virt-manager"])
    ISO --> Q
    Q -- "install vda" --> HDD[("hard disk: MBR + GRUB<br/>+ ext4 = installed system")]
```

## License

Educational material. Code: MIT. The Linux kernel and GRUB are downloaded separately and keep their own GPL licenses.
