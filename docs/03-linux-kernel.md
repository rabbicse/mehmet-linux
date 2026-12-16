# Lesson 3: A real Linux kernel, built from scratch

**Goal:** compile Linux from an almost empty configuration, write the first program it runs, and boot both from a GRUB CD image.

**Sources:** [`kernel/mehmet.config`](../kernel/mehmet.config), [`applications/init/init.c`](../applications/init/init.c), [`rootfs/initramfs.list`](../rootfs/initramfs.list), [`iso/grub.cfg`](../iso/grub.cfg)

## What we are building

```mermaid
flowchart LR
    subgraph ISO["mehmet-linux.iso"]
        G["GRUB<br/>boot/grub/"] 
        K["vmlinuz<br/>(bzImage, ~1 MB)"]
        R["initramfs.cpio.gz<br/>/init + /dev/console"]
    end
    G -->|loads| K
    G -->|loads| R
    K -->|unpacks into RAM, runs| I["/init = PID 1"]
    R -.contains.-> I
```

| Piece | What it is |
|-------|------------|
| **bzImage** | The compressed kernel. Contains its own small bootloader-facing header and decompressor |
| **initramfs** | A `cpio` archive the kernel unpacks into RAM as the first root filesystem |
| **/init** | The first userspace program. The kernel runs it as process ID 1 |
| **GRUB** | Loads both files into memory and passes the kernel a command line |

## Kernel configuration from scratch

Linux has ~20,000 options. Instead of the 1,500-line default configuration, we start from **`tinyconfig`**, the smallest kernel that can build. It can't print, run programs or read files. Then we add only what we need, with a reason for each line, in [`kernel/mehmet.config`](../kernel/mehmet.config):

```mermaid
flowchart LR
    T["tinyconfig<br/>(can't do anything)"] --> A["+ 64BIT<br/>long mode"]
    A --> B["+ PRINTK, TTY,<br/>SERIAL_8250, VGA_CONSOLE<br/>(can talk)"]
    B --> C["+ BINFMT_ELF<br/>(can run programs)"]
    C --> D["+ BLK_DEV_INITRD<br/>(can load initramfs)"]
    D --> E["+ PROC_FS, SYSFS,<br/>DEVTMPFS<br/>(can describe itself)"]
```

## Steps

### 1. Download the kernel source (once, ~150 MB)

```
make kernel-source
```

Expected: `sources/linux-7.3.9.tar.xz: OK` (checksum verified against kernel.org), then `kernel source ready`.

### 2. Configure

```
make kernel-config
```

This runs `tinyconfig`, then merges our options on top.

Look at the result:

```
grep -c '=y' build/kernel/.config
```

That's how many features are on (a few hundred, versus thousands in Ubuntu's kernel).

### 3. Compile the kernel

```
make kernel
```

Takes a few minutes. Expected last line: `Kernel: arch/x86/boot/bzImage is ready`.

```
ls -lh build/kernel/arch/x86/boot/bzImage
```

About 1 MB. Ubuntu's kernel is around 15 MB plus hundreds of MB of modules.

### 4. Build /init and the initramfs

```
make initramfs
```

See what's inside:

```
zcat build/initramfs.cpio.gz | cpio -itv
```

```
crw-------   1 root root  5, 1  dev/console
-rwxr-xr-x   1 root root ...    init
```

`/dev/console` is a *device node* (character device 5,1). The kernel opens it to connect `/init`'s output to the screen. We create it with the kernel's own `gen_init_cpio` tool, so no `sudo` is needed.

### 5. Build the bootable ISO

```
make iso
```

### 6. Boot it

```
make lesson3
```

You'll see the GRUB menu for 3 seconds, then Linux boot messages, then:

```
==============================================
   Welcome to Mehmet Linux!
==============================================
I am /init, process ID 1.
Kernel: Linux 7.3.9 on x86_64
Mounted /proc (kernel info as files)
Mounted /sys  (devices as files)
Mounted /dev  (device files)
...
```

Alternatives:

```
make lesson3-term
```
(inside the terminal; exit with `Ctrl+A`, then `X`)

```
make lesson3-direct
```
(skip GRUB: QEMU loads the kernel itself, the fastest way to test kernel changes)

### 7. Run the ISO in other virtual machines

The ISO file is **`build/mehmet-linux.iso`**. It boots with **BIOS (legacy) firmware only**, not UEFI.

- **QEMU by hand:** `qemu-system-x86_64 -accel kvm -m 256M -cdrom build/mehmet-linux.iso`
- **virt-manager (GUI, uses KVM):** install once with `sudo apt install -y virt-manager libvirt-daemon-system` and `sudo usermod -aG libvirt $USER`, then log out and back in. Create the VM without the wizard:
  `virt-install --connect qemu:///system --name mehmet-linux --memory 256 --osinfo generic --cdrom $PWD/build/mehmet-linux.iso --disk none --network none --noautoconsole`
  virt-install ejects the ISO after the first boot, so re-insert it once to keep it:
  `virsh -c qemu:///system change-media mehmet-linux hda $PWD/build/mehmet-linux.iso --insert --config`
- **VMware Workstation / Player:** `make vmware` creates `build/vmware/mehmet-linux.vmx`, a ready VM with BIOS firmware and the ISO inserted, and opens it. Or open that file from VMware's *File → Open*. Boot output also goes to `build/vmware/serial.log`.
- **VirtualBox / others:** new VM, type *Linux / Other Linux (64-bit)*, 256 MB RAM, no disk, ISO as optical drive, **EFI disabled**.

### 8. Verify automatically

```
make test
```

Expected: three `PASS` lines.

## What just happened inside the kernel

```mermaid
sequenceDiagram
    participant G as GRUB
    participant K as Kernel
    participant I as /init
    G->>K: jump to bzImage entry (setup code)
    K->>K: decompress, switch to 64-bit, set up page tables
    K->>K: start_kernel(): memory, interrupts, timers, scheduler
    K->>K: initialise drivers (8250 UART, VGA, keyboard)
    K->>K: unpack initramfs into rootfs (RAM)
    K->>I: run_init_process("/init")
    I->>K: uname() → "Linux 7.3.9 x86_64"
    I->>K: mount("proc", "/proc") …
    I->>K: open("/proc/cpuinfo"), read(), write() to console
    I->>K: pause() forever (PID 1 must never exit)
```

## Two consoles, one /dev/console

GRUB passes `console=tty0 console=ttyS0,115200`. The kernel prints its own messages to **every** console listed, but `/dev/console`, the stdout of `/init`, is only the **last** one: the serial port. So `init.c` opens `/dev/tty0` (screen) and `/dev/ttyS0` (serial) itself and writes each message to both. Try swapping the two `console=` options in `iso/grub.cfg` and compare.

## Exercises

1. Comment out `CONFIG_SERIAL_8250_CONSOLE=y`, then run `make kernel-config kernel iso lesson3`. What disappears from the terminal?
2. In `init.c`, let `main()` `return 0` instead of looping. Rebuild with `make iso`. What does the kernel print? (Hint: `Attempted to kill init!`)
3. Choose the second GRUB menu entry (verbose). How many more messages appear?
4. Add a line to `init.c` that prints `/proc/version`.

**Next:** Lesson 4 replaces our single `/init` with BusyBox: a shell and 300 standard Unix commands in one binary.
