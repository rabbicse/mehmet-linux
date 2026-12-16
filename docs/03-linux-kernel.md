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

### 7. Run the image in other virtual machines

The image is **`build/mehmet-linux.iso`**. It boots with **BIOS (legacy) firmware only**, not UEFI yet.

#### "ISO" does not mean CD

CDs and DVDs are obsolete, but the ISO *file format* is still how almost every Linux distribution ships. `grub-mkrescue` makes a **hybrid image**: the same file holds two boot structures, so firmware can boot it as either device type:

```
 mehmet-linux.iso (7.5 MB)
 ┌───────────────┬──────────────────────────────────────────────────┐
 │ sector 0: MBR │ ISO-9660 filesystem: /boot/vmlinuz,              │
 │ partition     │ /boot/initramfs.cpio.gz, /boot/grub/...          │
 │ table + GRUB  │ + El Torito boot record (used when it is a CD)   │
 │ boot code     │                                                  │
 └───────────────┴──────────────────────────────────────────────────┘
   ↑ used when it is a disk / USB stick   ↑ used when it is a CD
```

`make test` boots it as a **virtio disk** and as a **USB stick**, and `fdisk -l build/mehmet-linux.iso` shows its partition table. `make lesson3` and `make vm` attach it as a read-only virtio disk, the modern virtual disk type, so no CD drive is involved.

**Real hardware:** the same file can be written to a USB stick (e.g. with GNOME *Disks → Restore Disk Image*). It erases the stick completely. The PC must boot in **legacy BIOS / CSM** mode, because UEFI support comes in a later lesson.

- **QEMU by hand:** `qemu-system-x86_64 -accel kvm -m 256M -cdrom build/mehmet-linux.iso`
- **virt-manager (GUI, uses KVM):** install once with `sudo apt install -y virt-manager libvirt-daemon-system` and `sudo usermod -aG libvirt $USER`, then log out and back in. Then:
  `make vm` creates and starts the VM, `make vm-open` shows its screen, `make vm-delete` removes it.
  Don't use virt-manager's *New VM* wizard for this ISO: it treats the ISO as an installer and removes it after the first boot, so the next `reboot` or `poweroff` ends in "No bootable device". `make vm` creates the VM in *import* mode, where the CD is a permanent drive.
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

## Hello World: running a second program

`/init` starts [`/bin/hello`](../applications/hello/hello.c) as a **new process**, the same way every shell runs every command:

```mermaid
sequenceDiagram
    participant I as /init (PID 1)
    participant K as Kernel
    participant H as /bin/hello
    I->>K: pipe()  (a channel for hello's output)
    I->>K: fork()  (copy myself)
    K-->>H: new process, PID 20, still running init's code
    H->>K: execve("/bin/hello")  (replace my code with hello)
    H->>K: write("Welcome to Mehmet's World!")  → into the pipe
    I->>I: read pipe, copy text to screen + serial
    H->>K: exit(0)
    I->>K: waitpid()  → "exited with status 0"
```

## The boot screen: OS identity and system information

The default GRUB entry boots with `quiet`, so the kernel only prints warnings and the screen ends cleanly at the `mehmet#` prompt. The second entry, *verbose*, shows every kernel message. Inside the shell, `dmesg` shows the full kernel log at any time.

Every value on the info screen comes from the kernel:

| Line | Where it comes from |
|------|---------------------|
| OS | `/etc/os-release`, the standard identity file of every Linux distribution ([`rootfs/etc/os-release`](../rootfs/etc/os-release)) |
| root@mehmet-linux | `/etc/hostname` → `sethostname()` system call |
| Kernel `7.3.9-mehmet` | `uname()` system call. `-mehmet` comes from `CONFIG_LOCALVERSION` |
| Build, Compiler | `/proc/version`. The `make kernel` target sets `KBUILD_BUILD_USER=mehmet` and `KBUILD_BUILD_HOST=mehmet-linux` |
| Uptime, Memory, Processes | `sysinfo()` system call |
| CPU | `/proc/cpuinfo` |
| Mounts, Boot args | `/proc/mounts`, `/proc/cmdline` |

Colours and `clear` are **ANSI escape codes**: byte sequences such as `ESC [ 2 J` that the screen driver treats as commands instead of text.

## The mini shell: reboot and power off

After the hello program, `/init` waits for commands on the screen *and* the serial port:

```
mehmet# help       list commands
mehmet# info       system + kernel information
mehmet# hello      run /bin/hello
mehmet# dmesg      kernel message log
mehmet# clear      clear the screen
mehmet# reboot
mehmet# poweroff
```

Linux never switches off on its own. A program must ask the kernel with the **`reboot()` system call**. On Ubuntu, systemd does this; here our `init` does:

| You do | What happens |
|--------|--------------|
| type `poweroff` | `init` calls `reboot(RB_POWER_OFF)` → kernel uses **ACPI** to switch the machine off |
| type `reboot` | `init` calls `reboot(RB_AUTOBOOT)` → machine restarts at the GRUB menu |
| press **Ctrl+Alt+Del** (virt-manager: *Send Key* menu) | `init` called `reboot(RB_DISABLE_CAD)` at boot, so the kernel sends it `SIGINT` → `init` reboots |
| click **Shut Down** in virt-manager | the VM's ACPI power button → kernel input device `/dev/input/eventN` → `init` reads `KEY_POWER` → powers off |

Power off needs these extra kernel options (bottom of [`kernel/mehmet.config`](../kernel/mehmet.config)): `PCI`, `ACPI`, `ACPI_BUTTON`, `INPUT_EVDEV`. Without ACPI, `reboot(RB_POWER_OFF)` can only halt the CPU and the window stays open.

`make test` checks this automatically: it types `poweroff` over the serial port and passes only if the virtual machine really switches itself off.

## Two consoles, one /dev/console

GRUB passes `console=tty0 console=ttyS0,115200`. The kernel prints its own messages to **every** console listed, but `/dev/console`, the stdout of `/init`, is only the **last** one: the serial port. So `init.c` opens `/dev/tty0` (screen) and `/dev/ttyS0` (serial) itself and writes each message to both. Try swapping the two `console=` options in `iso/grub.cfg` and compare.

## Exercises

1. Comment out `CONFIG_SERIAL_8250_CONSOLE=y`, then run `make kernel-config kernel iso lesson3`. What disappears from the terminal?
2. In `init.c`, let `main()` `return 0` instead of the shell loop. Rebuild with `make iso`. What does the kernel print? (Hint: `Attempted to kill init!`)
3. Choose the second GRUB menu entry (verbose). How many more messages appear?
4. Add a shell command `version` that prints `/proc/version`.
5. Remove `CONFIG_ACPI=y` from the config, rebuild, and type `poweroff`. What happens instead?

**Next:** Lesson 4 replaces our single `/init` with BusyBox: a shell and 300 standard Unix commands in one binary.
