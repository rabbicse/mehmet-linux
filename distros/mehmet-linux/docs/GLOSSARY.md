# Glossary

Every technical word used in the lessons, in plain language. The lesson where it first matters is in brackets.

| Word | Meaning |
|------|---------|
| **ACPI** | Advanced Configuration and Power Interface. How a PC's firmware lets the OS switch the power off, read the power button, and so on. [3] |
| **Assembler / assembly** | Assembly is the human-readable form of machine code, one line per CPU instruction. An assembler (`nasm`) turns it into bytes. [1] |
| **BIOS** | Basic Input/Output System. The firmware in a chip on the motherboard of older PCs; it runs first, tests the hardware and loads the boot sector. QEMU's BIOS is called SeaBIOS. [1] |
| **Boot sector** | The first 512-byte sector of a disk. The BIOS loads it to `0x7C00` and runs it if it ends with `55 AA`. [1] |
| **Bootloader** | The program that loads the OS kernel into memory and starts it. Ours (lesson 2) or GRUB (lesson 3+). [2] |
| **bzImage / vmlinuz** | The compressed Linux kernel file that the bootloader loads. [3] |
| **Command line (kernel)** | Text that the bootloader passes to the kernel, such as `console=ttyS0 quiet`. Visible in `/proc/cmdline`. [3] |
| **Control register (CR0, CR3, CR4)** | Special CPU registers whose bits switch CPU features on and off: protected mode, paging, PAE. [2] |
| **cpio** | A simple archive format (like zip, without compression). The initramfs is a cpio archive. [3] |
| **CPUID** | A CPU instruction that tells a program what the CPU is and what it supports. [2] |
| **CSM / Legacy boot** | Compatibility Support Module: lets a UEFI PC boot old-style BIOS media like ours. [4] |
| **Device node** | A file in `/dev` that represents a device, for example `/dev/console`. Reading/writing it talks to the driver. [3] |
| **ELF** | Executable and Linkable Format: the file format of Linux programs. [3] |
| **Emulator** | A program that pretends to be a whole computer. We use QEMU. [0] |
| **execve()** | System call: replace the current process's program with another program. [3] |
| **ext4** | The standard Linux filesystem. GRUB's `ext2` module reads ext2, ext3 and ext4. [4] |
| **Filesystem** | The way files and folders are organised on a partition: names, sizes, which sectors hold which file. [4] |
| **Firmware** | Software stored in a chip on the hardware itself: BIOS, UEFI. [1] |
| **fork()** | System call: make a copy of the current process. Returns the child's PID to the parent, and 0 to the child. [3] |
| **GDT** | Global Descriptor Table: the table of memory segments the CPU needs before entering protected or long mode. [2] |
| **GPT** | GUID Partition Table: the modern partition table used with UEFI. Successor of MBR. [4] |
| **GRUB** | GRand Unified Bootloader: the bootloader used by Ubuntu and most Linux distributions. [3] |
| **Host / guest** | Host = your real computer. Guest = the emulated computer inside QEMU. [0] |
| **Hybrid image** | One image file that boots as a CD *and* as a disk / USB stick. [3] |
| **I/O port** | A numbered address for talking to a hardware chip with the `in` and `out` instructions. The serial port is `0x3F8`. [1] |
| **Identity map** | Page tables where virtual address = physical address. [2] |
| **initramfs** | A cpio archive the kernel unpacks into RAM as the first root filesystem. It contains `/init`. [3] |
| **Interrupt (`int`)** | A way to call firmware/kernel code (`int 0x10`), or a hardware signal that stops the CPU to handle an event. [1] |
| **Kernel** | The core of the OS: owns the hardware, manages memory and processes, offers system calls. [3] |
| **KVM** | Kernel-based Virtual Machine: lets QEMU use your CPU's virtualisation features, so the guest runs at nearly full speed. [3] |
| **LBA** | Logical Block Address: sector number on a disk, counting from 0. [4] |
| **Little-endian** | Storing the lowest byte of a number first. x86 is little-endian, so `0xAA55` is stored as `55 AA`. [1] |
| **Live system** | An OS that runs from a read-only medium (ISO, USB) without being installed. [4] |
| **Long mode** | The CPU's 64-bit mode. Requires paging. [2] |
| **MBR** | Master Boot Record: sector 0 of a disk, holding boot code, the partition table and `55 AA`. [4] |
| **Module (GRUB)** | A GRUB add-on file (`*.mod`), loaded with `insmod`: a driver or command. [4] |
| **Mount** | Attach a filesystem to a folder, so its files appear there. [3] |
| **MSR** | Model-Specific Register: a CPU register read and written with `rdmsr` / `wrmsr`, such as `EFER`. [2] |
| **Paging / page tables** | Translation of virtual addresses to physical RAM addresses through tables built by the OS. [2] |
| **Partition** | A range of sectors on a disk used for one purpose, usually one filesystem. [4] |
| **PID / PID 1** | Process ID: the number of a running program. PID 1 is the first process (`/init`) and must never exit. [3] |
| **Pipe** | A one-way channel between two processes: what one writes, the other reads. [3] |
| **POST** | Power-On Self-Test: the firmware's hardware check at start-up. [1] |
| **Protected mode** | The CPU's 32-bit mode. [2] |
| **Real mode** | The 16-bit mode every x86 CPU starts in, compatible with the 1978 8086. [1] |
| **Root filesystem (`/`)** | The filesystem at the top of the folder tree. In our system it lives in RAM. [3] |
| **Sector** | The smallest unit a disk reads or writes: 512 bytes. [1] |
| **Serial port / UART** | A simple chip that sends and receives text one byte at a time. COM1 is at port `0x3F8`. [0] |
| **Signal** | A small message the kernel sends to a process, such as `SIGINT` (interrupt). [3] |
| **Splash screen** | The picture shown while a computer boots. Ours is GRUB's graphical menu. [4] |
| **Static linking** | Copying the libraries a program needs into the program file itself. [3] |
| **System call** | A request from a program to the kernel: `open`, `read`, `write`, `fork`, `reboot` … [3] |
| **tinyconfig** | The smallest Linux kernel configuration that compiles. Our starting point. [3] |
| **UEFI** | Unified Extensible Firmware Interface: the modern replacement for the BIOS. [1] |
| **User space / kernel space** | Programs run in user space with limited rights; the kernel runs in kernel space with full control of the hardware. [3] |
| **VGA text mode** | The 80×25 character screen at memory `0xB8000`: 2 bytes per cell (character + colour). [2] |
| **virtio** | A family of fast virtual devices (disk, network) designed for virtual machines. [3] |
| **Virtual filesystem** | A filesystem whose files are generated by the kernel, not stored on a disk: `/proc`, `/sys`, `/dev`. [3] |
