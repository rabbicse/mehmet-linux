# Mehmet Linux: system design

## Goals

1. **Learn by building.** Every layer is either written by us or configured from a minimal starting point, so nothing happens without an explanation.
2. **One command per step.** Every step is a `make` target with a clear success message, so nobody has to type long commands.
3. **Always verifiable.** `make test` boots each lesson headless and checks the serial output. A lesson is "done" only when its test passes.
4. **Safe for the host.** Everything runs in QEMU. The host's bootloader, disks and kernel are never touched, and no step needs root except installing packages (the installed system's filesystem image is built with `mke2fs -d`, without root; the disk itself is written by our installer inside the VM).
5. **Reproducible.** Pinned kernel version, checksum-verified download, sources separate from generated files.

## Repository layout

```
mehmet-linux/
├── Makefile                 single entry point: `make help`
├── README.md                overview + diagrams
├── docs/                    one guide per lesson, GLOSSARY.md, this design doc
│
├── bootloader/              ── written by us (assembly) ──
│   ├── lesson1/boot.asm         512-byte boot sector
│   └── lesson2/
│       ├── stage1.asm           boot sector: loads stage 2 from disk
│       ├── stage2.asm           A20, GDT, paging, 64-bit long mode
│       └── io16.asm             shared: BIOS print + COM1 serial
│
├── kernel/
│   └── mehmet.config        our kernel options, layered on tinyconfig
│
├── applications/
│   ├── init/init.c          PID 1: the first userspace program + mini shell
│   ├── hello/hello.c        a second program, started with fork + execve
│   └── installer/install.c  /bin/install: live ISO -> hard disk (lesson 4)
│
├── rootfs/
│   ├── initramfs.list       what goes inside the initramfs archive
│   └── etc/                 os-release, hostname
│
├── iso/
│   ├── grub.cfg             GRUB menu of the live ISO
│   ├── grub-installed.cfg   GRUB menu of the installed system
│   └── theme/               splash.png, theme.txt, splash.cfg: graphical menu
│
├── scripts/
│   ├── get-kernel.sh        download + verify + unpack Linux
│   ├── make-install-files.sh  rootfs.img + GRUB stages the installer copies
│   ├── make-splash.py       draws iso/theme/splash.png
│   ├── vm.sh                virt-manager VMs (live image / installed disk)
│   ├── test-boot.sh         headless QEMU boot test
│   ├── test-poweroff.sh     checks that `poweroff` really switches off
│   └── test-install.sh      install from the ISO, reboot, check persistence
│
├── sources/   (git-ignored) downloaded upstream code (Linux)
└── build/     (git-ignored) everything generated; safe to delete
```

Planned folders, added when their lesson arrives: `drivers/` (lesson 6), `toolchain/` (lesson 7), `device-tree/` (lesson 8), `firmware/` and `boards/` (lesson 9).

## Design rules

| Rule | Why |
|------|-----|
| Source and output never mix: outputs go only to `build/` | `build/` can be deleted any time, and git stays clean |
| Kernel built out-of-tree (`O=build/kernel`) | The downloaded source stays pristine and can be reused or re-verified |
| Our kernel config is a *fragment*, not a full `.config` | 25 readable lines instead of 1,500 generated ones; each line has a reason |
| Every lesson prints to COM1 serial | The same output works in a window, in a terminal and in automated tests |
| Upstream versions pinned (`KVER` in Makefile) | Lessons don't break when a new kernel is released |
| No root for building | `gen_init_cpio` creates device nodes without `sudo mknod` |

## Build pipeline

```mermaid
flowchart LR
    subgraph L12["Lessons 1–2"]
        A1[boot.asm] -->|nasm| A2[lesson1.img]
        B1[stage1.asm] -->|nasm| B3
        B2[stage2.asm] -->|nasm| B3[lesson2.img]
    end
    subgraph L3["Lesson 3"]
        K0[kernel.org tarball] -->|get-kernel.sh<br/>sha256 check| K1[sources/linux]
        K1 -->|tinyconfig| K2[.config]
        K3[mehmet.config] -->|merge_config.sh| K2
        K2 -->|make bzImage| K4[bzImage]
        I1[init.c] -->|gcc -static| I2[init]
        I2 --> I3
        I4[initramfs.list] -->|gen_init_cpio + gzip| I3[initramfs.cpio.gz]
        K4 --> ISO
        I3 --> ISO
        G[grub.cfg + theme] -->|grub-mkrescue| ISO[mehmet-linux.iso]
    end
    subgraph L4["Lesson 4"]
        K4 --> D1
        I2 --> D1
        GI[grub-installed.cfg] --> D1["make-install-files.sh:<br/>mke2fs -d → rootfs.img,<br/>grub-mkimage → core.img"]
        D1 -->|"/mehmet/ in the ISO"| ISO
        IN[install.c] -->|gcc -static| I3
    end
    A2 --> Q(["QEMU / make test"])
    B3 --> Q
    ISO --> Q
    Q -->|"install vda"| HDD[("hard disk")]
```

## Runtime: boot sequence of lesson 3

```mermaid
sequenceDiagram
    participant FW as SeaBIOS (firmware)
    participant G as GRUB
    participant K as Linux kernel
    participant I as /init (PID 1)
    FW->>FW: POST, find bootable disk (our hybrid image)
    FW->>G: load GRUB from sector 0 (MBR), jump (16-bit)
    G->>G: read grub.cfg, show menu
    G->>K: load bzImage + initramfs into RAM,<br/>pass command line, switch CPU mode
    K->>K: decompress itself, set up paging,<br/>start CPU, memory, drivers
    K->>K: unpack initramfs into RAM filesystem
    K->>I: execute /init
    I->>K: syscalls: uname(), mount(proc/sys/dev)
    I->>I: banner + system info, run /bin/hello, mini shell
```

## How the layers map to hardware

```mermaid
flowchart TB
    U["Userspace: /init (C)<br/>uses system calls only"]
    S["System call interface<br/>uname, mount, open, read, write"]
    KS["Kernel subsystems<br/>scheduler · memory manager · VFS (proc, sysfs, devtmpfs)"]
    D["Drivers<br/>8250 UART · VGA console · keyboard"]
    H["Hardware (emulated by QEMU)<br/>CPU · RAM · COM1 0x3F8 · VGA 0xB8000"]
    U --> S --> KS --> D --> H
```

In lessons 1–2 *our* code talked to the hardware directly (port `0x3F8`, memory `0xB8000`). In lesson 3 the kernel's drivers do it, and our program only asks the kernel through system calls. That separation is the core idea of an operating system.

## Roadmap to real hardware

```mermaid
flowchart LR
    X1["x86-64 in QEMU<br/>lessons 1–6"] --> X2["ARM64 in QEMU<br/>cross-compile, lesson 7"]
    X2 --> X3["Device Tree<br/>lesson 8"]
    X3 --> X4["Real board<br/>UART console first,<br/>lesson 9"]
    X4 --> X5["Mehmet Linux 1.0<br/>lesson 10"]
```

Porting to a new device needs: the CPU architecture, the boot firmware (U-Boot / UEFI), the memory map, and documentation for the board's UART, interrupt controller and timers. A serial console is always the first thing to get working, which is why every lesson here already uses one.
