# Lesson 4: Install Mehmet Linux on a hard disk, from the live ISO

**Goal:** do what you do with Ubuntu: start a computer with an **empty hard disk** from the ISO (the *live* system, running from RAM), type `install`, and Mehmet Linux partitions the disk, copies itself onto it and installs GRUB. After that the computer boots from its own disk, with no ISO, and files you create are **kept** across reboots.

**Sources:** [`applications/installer/install.c`](../applications/installer/install.c) (the installer), [`kernel/mehmet.config`](../kernel/mehmet.config) (disk drivers, bottom), [`iso/grub-installed.cfg`](../iso/grub-installed.cfg) (menu of the installed system), [`scripts/make-install-files.sh`](../scripts/make-install-files.sh) (prepares the files the installer copies), [`iso/theme/`](../iso/theme/) (splash screen)

**Time:** about 2 hours.

**You need from earlier lessons:** sector 0 and `55 AA` (lesson 1), stage 1 loading stage 2 (lesson 2), GRUB, kernel, initramfs, system calls, `/init` (lesson 3).

---

## Concepts

### 1. Live system vs. installed system

```mermaid
flowchart LR
    subgraph Before["Before: live (lesson 3)"]
        I1["ISO"] -->|GRUB loads| K1["kernel + initramfs"]
        K1 --> R1["/ = RAM<br/>lost at power off"]
    end
    subgraph After["After install (this lesson)"]
        D2["hard disk vda"] -->|GRUB loads| K2["kernel"]
        K2 -->|"mounts root=PARTUUID=…"| R2["/ = ext4 on vda1<br/>kept forever"]
    end
    Before -->|"install vda"| After
```

| | Live (ISO / USB) | Installed (hard disk) |
|-|------------------|------------------------|
| Started from | the ISO | the computer's own disk |
| `/` (root filesystem) | initramfs, unpacked into **RAM** | **ext4** partition on the disk |
| After power off | everything you did is gone | files are kept |
| Initramfs needed? | yes, it *is* the system | no (our kernel has the disk drivers built in) |

### 2. Partitions and the partition table

A disk is a long row of 512-byte sectors, numbered from 0 (**LBA**, Logical Block Address). A **partition** is a range of sectors used for one purpose, usually one filesystem. The **partition table** lists the partitions.

The classic PC partition table lives *inside the boot sector*, the **MBR** (Master Boot Record). Lesson 1's boot sector had 510 bytes of code; a real MBR shares the sector:

```
 Sector 0 (512 bytes) = MBR
 ┌─────────────────────────────┬─────────┬──────────────────────────┬───────┐
 │ boot code (GRUB boot.img)   │ disk ID │ partition table          │ 55 AA │
 │ bytes 0 … 439               │ 440-443 │ 446 … 509: 4 × 16 bytes  │       │
 └─────────────────────────────┴─────────┴──────────────────────────┴───────┘
```

Each 16-byte entry says: bootable or not (`0x80`), type (`0x83` = Linux), first sector, number of sectors. The 4-byte **disk ID** plus the partition number make the partition's unique name, its **PARTUUID**, for example `4d1f20aa-01`.

(Newer PCs use **GPT**, a bigger partition table that goes with UEFI. The idea is the same; MBR is simpler to read by hand.)

### 3. Filesystems

A partition is only raw sectors. A **filesystem** organises them into files and folders. **ext4** is the standard Linux filesystem. Making an empty filesystem is called **formatting**.

Our installer does not format and copy file by file. It writes a **ready-made filesystem image** (`rootfs.img`, built on your PC) onto the partition, then asks the kernel to **grow** the filesystem to fill the whole partition. Many real installers work this way (*image-based install*), because it is fast and always gives the same result.

### 4. How GRUB boots from a disk

A boot sector has only 440 bytes for code: far too small to understand partitions or ext4. So GRUB is split into stages, exactly like our lesson 2 bootloader:

```mermaid
flowchart LR
    B["BIOS"] -->|"loads LBA 0<br/>to 0x7C00"| BI["boot.img<br/>440 bytes, in the MBR"]
    BI -->|"loads LBA 1"| C1["core.img, 1st sector"]
    C1 -->|"loads LBA 2 … 66"| C2["core.img, rest<br/>drivers: biosdisk,<br/>part_msdos, ext2, search"]
    C2 -->|"search --label MEHMET"| P["partition 1 (ext4)<br/>/boot/grub/grub.cfg"]
    P -->|"menu + splash"| K["/boot/vmlinuz<br/>root=PARTUUID=…"]
```

- **`boot.img`** = GRUB's stage 1, like our `stage1.asm`: it only loads the next sector.
- **`core.img`** = like our stage 2, but with small drivers: read sectors through the BIOS (`biosdisk`), understand the MBR (`part_msdos`), read ext2/3/4 (`ext2`), find a partition by its label (`search`).
- core.img goes in the **gap** between the MBR and the first partition. That is why partitions start at sector 2048 (1 MiB): it leaves room for the bootloader.
- Everything else (menu, fonts, splash picture, more drivers called **modules**) is read as normal files from the partition.

### 5. The kernel needs disk drivers now

In lesson 3 the kernel never touched a disk: GRUB put everything into RAM. Now the kernel must **find the disk, read the partition table, and mount ext4** by itself. New options at the bottom of [`kernel/mehmet.config`](../kernel/mehmet.config):

| Option | Why |
|--------|-----|
| `BLOCK`, `BLK_DEV` | the block layer: support for any device made of sectors |
| `VIRTIO_PCI`, `VIRTIO_BLK` | virtio disks `/dev/vda`: QEMU, KVM, virt-manager |
| `ATA`, `SATA_AHCI`, `ATA_PIIX`, `SCSI`, `BLK_DEV_SD`, `BLK_DEV_SR` | SATA/IDE disks `/dev/sda` and CD drives `/dev/sr0`: real PCs, VMware, VirtualBox |
| `MSDOS_PARTITION` | read an MBR partition table → `/dev/vda1` appears |
| `EXT4_FS` | mount the installed system |
| `ISO9660_FS` | the installer mounts the ISO to read the files it copies |
| `DEVTMPFS_MOUNT` | with no initramfs, mount `/dev` automatically before starting `/init` |

### 6. The final disk

```
 /dev/vda (512 MiB)
 LBA 0       ┌──────────────────────────────────────────────┐
             │ MBR: GRUB boot.img · disk ID · table · 55AA  │
 LBA 1       ├──────────────────────────────────────────────┤
             │ GRUB core.img (~33 KiB)                      │
 LBA 67      ├──────────────────────────────────────────────┤
             │ empty gap                                    │
 LBA 2048    ├──────────────────────────────────────────────┤  /dev/vda1: ext4, label MEHMET
             │ /init  /bin/hello  /etc/…  /root/            │  = "/" of the installed system
             │ /boot/vmlinuz                                │
             │ /boot/grub/grub.cfg  fonts/  themes/  i386-pc/│
             │ … free space for your files …                │
 last sector └──────────────────────────────────────────────┘
```

---

## Steps

### Step 1: Rebuild the kernel with disk drivers

**Do:**

```
make kernel-config
```

```
make kernel
```

**You should see:** new lines like `CC drivers/block/virtio_blk.o` and `CC fs/ext4/super.o`, then `OK: kernel built`.

**What happened:** the options from concept 5 were added to the kernel. Check:

```
grep -E "VIRTIO_BLK|EXT4_FS=|ISO9660" build/kernel/.config
```

### Step 2: Read the installer

**Do:** open [`applications/installer/install.c`](../applications/installer/install.c). `main()` follows 6 numbered steps; the comment at the top of the file lists them.

**What happened:** every step is one or two system calls:

| Step | Code | System call |
|------|------|-------------|
| 1. find the ISO | try `mount(dev, "/cdrom", "iso9660")` on every disk in `/sys/block`, until `/cdrom/mehmet/rootfs.img` exists | `mount` |
| 2. partition table | fill a 512-byte array: boot code, disk ID, one partition entry (`0x80`, `0x83`, start 2048, size), `55 AA` | (in memory) |
| 3. install GRUB | write `core.img` at byte 512 (sector 1), then the MBR at byte 0 of `/dev/vda` | `pwrite` |
| 4. re-read partitions | ask the kernel to read the new table: `/dev/vda1` appears | `ioctl(BLKRRPART)` |
| 5. copy the system | copy `rootfs.img` onto `/dev/vda1`, 1 MiB at a time | `read`, `pwrite` |
| 6. grow ext4 | mount `/dev/vda1`, ask ext4 to grow to the partition size | `mount`, `ioctl(EXT4_IOC_RESIZE_FS)` |

Notice there is no special "disk API": `/dev/vda` is a file. Writing byte 0 of that file writes sector 0 of the disk.

Safety: `install` with no disk name only **lists** disks. It never offers the ISO itself, read-only disks or CD drives.

### Step 3: Build the ISO

**Do:**

```
make iso
```

**You should see:** `OK: installer files -> build/isoroot/mehmet (system image 16 MiB)` and then `OK: bootable ISO`.

**What happened:** [`scripts/make-install-files.sh`](../scripts/make-install-files.sh) prepared what the installer copies, inside the ISO's folder `/mehmet/`:

| File | What it is | How it is made |
|------|------------|----------------|
| `rootfs.img` | the installed system: an ext4 filesystem, label `MEHMET` | `mke2fs -d build/rootfs-disk` fills a new filesystem from a folder, no mount, no root |
| `boot.img` | GRUB stage 1 (MBR code) | copied from `/usr/lib/grub/i386-pc/` |
| `core.img` | GRUB stage 2 | `grub-mkimage` with 5 drivers and a 2-line start-up script: `search --label MEHMET`, `set prefix=…/boot/grub` |

The live initramfs also got a new program: `/bin/install`.

Look inside the system image without mounting it:

```
debugfs -R "ls -l /" build/isoroot/mehmet/rootfs.img
```

### Step 4: Start a computer with an empty disk and the ISO

**Do:**

```
make hdd-erase
```

```
make install-run
```

**You should see:** the splash screen with the entry **"Mehmet Linux 0.1 (live, runs from RAM)"**, then the boot screen with:

```
Root      RAM (live system, nothing is saved). Type: install
```

**What happened:** `make hdd-erase` created `build/hdd.img`: a 512 MiB file full of zeros, a brand-new empty disk. QEMU got two disks, like a new PC with a USB stick plugged in:

| Disk | Boot order | Name inside Linux |
|------|------------|-------------------|
| `build/hdd.img` (empty) | 2nd | `/dev/vda` (it is connected first) |
| `build/mehmet-linux.iso` | **1st** (`bootindex=1`) | `/dev/vdb` |

Why does the ISO boot first? The BIOS tries only the *first* hard disk in its list; if that one has no `55 AA` it does not try the next hard disk. Real PCs are the same, which is why you choose the USB stick in the boot menu to install an OS.

### Step 5: List the disks

**Do:** in the Mehmet Linux window, type:

```
install
```

**You should see:**

```
Disks you can install Mehmet Linux on:
  vda       512 MiB
To ERASE a disk and install on it, type for example:  install vda
```

**What happened:** the installer read `/sys/block/` (the kernel lists every disk there), skipped `vdb` because it holds the ISO, and showed the size from `/sys/block/vda/size`.

### Step 6: Install

**Do:**

```
install vda
```

**You should see:**

```
Installing Mehmet Linux on /dev/vda (512 MiB). Everything on it is erased.
[1/6] installation medium: /dev/vdb mounted at /cdrom
[2/6] partition table: /dev/vda1, sectors 2048-1048575, type 83 (Linux)
[3/6] GRUB: boot.img in the MBR, core.img in sectors 1-66
[4/6] kernel re-read the partition table: /dev/vda1 exists
[5/6] copying the system (ext4 filesystem image) to /dev/vda1
        6%  (1 of 16 MiB)
       12%  (2 of 16 MiB)
      ...
      100%  (16 of 16 MiB)
[6/6] filesystem grown to 502 MiB

Done! Mehmet Linux is installed on /dev/vda.
```

**What happened:** the 6 steps of the installer, each printing one line. The filesystem image was only 16 MiB; step 6 grew it to fill the 511 MiB partition (502 MiB usable after ext4's own tables). Check the partition from the shell:

```
ls /dev
```

`vda1` is there now.

### Step 7: Boot from the disk, without the ISO

First, what happens if you just reboot with the ISO still in? Type `reboot`. The ISO's menu now has a new first entry, **"Boot the installed system from the hard disk"**, and boots it after 5 seconds. [`iso/grub.cfg`](../iso/grub.cfg) checks partition 1 of the first disks for `/boot/grub/grub.cfg` and `/etc/os-release`, and if it finds them, hands over to that menu with `configfile`. Ubuntu's ISO has the same idea ("Boot from next volume").

Now really remove the ISO. **Do:** type `poweroff`, then start the computer with **only** the disk:

```
make hdd-run
```

**You should see:** the splash, now with the entry **"Mehmet Linux 0.1 (installed on disk)"**, then:

```
Root      /dev/vda1, ext4, 502 MiB, on disk: files are kept (boot #1)
```

**What happened:** there is no ISO any more. The chain is:

1. BIOS → `boot.img` from the disk's MBR → `core.img` from sectors 1–66 (concept 4).
2. core.img: `search --label MEHMET` → finds `vda1` → reads `/boot/grub/grub.cfg` from it.
3. That menu ([`iso/grub-installed.cfg`](../iso/grub-installed.cfg)) reads the partition's ID with `probe --part-uuid` and starts the kernel with `root=PARTUUID=…-01 rw rootwait init=/init`. There is **no `initrd` line**.
4. The kernel finds the virtio disk, reads its partition table, finds the partition with that PARTUUID, mounts it as `/` (ext4, read-write), mounts `/dev`, and runs `/init` **from the disk**.
5. `/init` checks what `/` is (`statfs()` returns the ext4 magic number `0xEF53`) and counts the boot in the file `/etc/boot-count`.

### Step 8: Prove that files are kept

**Do:** type each line:

```
echo my first saved file > /root/note.txt
```

```
cat /root/note.txt
```

```
reboot
```

After the reboot:

```
cat /root/note.txt
```

**You should see:** `my first saved file` again, and the info screen now says `(boot #2)`.

**What happened:** `echo … > file` called `open()` + `write()` on the ext4 filesystem, then `sync()` to push it to the disk. Before rebooting, `init` calls `sync()` and remounts `/` read-only, so the filesystem is clean. In the live system the same commands work, but the file is in RAM and is gone after a reboot. Try it!

Other new commands: `ls /boot`, `df` (size and free space of `/`), `cat /etc/os-release`.

### Step 9: The same in virt-manager

**Do:**

```
make vm-install
```

**You should see:** `OK: VM 'mehmet-linux-install' started: empty disk vda + ISO vdb. In it, type: install vda`. Open virt-manager and double-click the VM.

Then, in the VM:

1. type `install vda`
2. type `reboot`: the ISO's menu boots the installed system by default (`Root /dev/vda1 … (boot #1)`)
3. type `poweroff`, then remove the ISO:
   ```
   make vm-eject
   ```
4. start the VM again in virt-manager (▶): it boots from its own disk, with no ISO at all.

**What happened:** [`scripts/vm.sh`](../scripts/vm.sh) made a VM like a new PC with a USB stick: an empty 512 MiB disk (`build/vm-hdd.img`, `vda`) and the ISO (`vdb`), with the ISO first in the boot order. `make vm-eject` takes the ISO out of the VM's settings (`virsh detach-disk`), like pulling out the USB stick.

To start over: `./scripts/vm.sh delete-install`, then `make vm-install`.

### Step 10: The splash screen

The GRUB menu of both the ISO and the installed disk is graphical:

| File | Role |
|------|------|
| [`iso/theme/splash.cfg`](../iso/theme/splash.cfg) | switch to graphics mode, load the font and the theme. Both menus load it with `source` |
| [`iso/theme/splash.png`](../iso/theme/splash.png) | the background picture, 1024×768 |
| [`iso/theme/theme.txt`](../iso/theme/theme.txt) | where to draw the menu, the help text and the countdown |

Two details matter:

- The `if loadfont …` block is a safety net: without graphics GRUB keeps the text menu and still boots.
- **`set gfxpayload=text`** puts the screen back into 80×25 text mode before Linux starts. Our kernel only has the VGA text console; without this line the Linux screen would stay black.

The picture is drawn by [`scripts/make-splash.py`](../scripts/make-splash.py) with the **same pixel font** as the banner in `init.c`. To change it, edit the script, then run `make splash` and `make iso`.

### Step 11: Make a live USB stick (real hardware)

The ISO is a **hybrid image**: written byte for byte onto a USB stick, it boots as a live USB, and from there `install sda` installs onto a real disk. (Only try that on a computer whose disk you really want to erase.)

**Do:**

```
make usb
```

It prints the steps and never writes to a device itself. With the mouse:

1. Plug in a USB stick. **Everything on it will be erased.**
2. Open the app **Disks**.
3. Select the USB stick on the left. Check name and size: it must be the stick, not your computer's disk.
4. **⋮** menu → **Restore Disk Image…** → choose `build/mehmet-linux.iso` → **Start Restoring…**

Then restart the PC, open its boot menu (often F12, F11 or Esc) and choose the stick.

**If it goes wrong:** our image boots only with **Legacy / CSM (BIOS)** firmware. Many PCs from 2020 on are UEFI-only, or have CSM switched off. UEFI support is a planned lesson.

### Step 12: Test it

**Do:**

```
make test
```

**You should see**, at the end:

```
PASS: installed from the live ISO onto an empty disk
PASS: disk boots without the ISO, / is ext4 on /dev/vda1
PASS: files survive a reboot (boot #2, /root/test.txt kept)
```

…and one more line: `PASS: with the ISO still in, its menu boots the installed disk (boot #3)`.

**What happened:** [`scripts/test-install.sh`](../scripts/test-install.sh) did everything a person would: boot the ISO with an empty disk, type `install vda` on the serial port, power off, boot the disk alone, write a file, reboot, check the file and the boot counter, and finally boot with the ISO still attached.

---

## Checkpoint

<details><summary>1. Why does the partition start at sector 2048?</summary>

The 1 MiB gap before it holds GRUB's core.img, which is too big for the 440 bytes of the MBR. It also aligns partitions to 1 MiB, which is faster on SSDs.
</details>

<details><summary>2. The installer writes the MBR as one 512-byte block. What is in it?</summary>

Bytes 0–439: GRUB's boot.img code. 440–443: a random disk ID. 446–461: partition entry 1. 462–509: three empty entries. 510–511: `55 AA`.
</details>

<details><summary>3. Why is no initramfs needed for the installed system?</summary>

The kernel has the virtio, SATA, MBR and ext4 drivers built in (`=y`), so it can mount `/` by itself. Ubuntu's kernel has them as modules (`=m`), which live *on* the disk, so it needs an initramfs to load them first.
</details>

<details><summary>4. Why <code>root=PARTUUID=…</code> instead of <code>root=/dev/vda1</code>?</summary>

The name depends on the hardware: the same disk is `vda` with virtio, `sda` with SATA, `nvme0n1` on NVMe. The PARTUUID is stored in the MBR itself, so it always points to the right partition.
</details>

<details><summary>5. How does <code>/init</code> know whether it runs live or installed?</summary>

`statfs("/")` returns the filesystem type: ext4 (`0xEF53`) means the disk; the initramfs is a RAM filesystem.
</details>

<details><summary>6. Why does <code>init</code> remount <code>/</code> read-only before powering off?</summary>

So every pending write reaches the disk and ext4 is marked clean. Otherwise the next boot would have to replay the journal to repair it.
</details>

## Exercises

1. Make the disk bigger: change `HDD_MB` in the Makefile to 1024, run `make hdd-erase install-run`, install, and check with `df`.
2. Break the label: in `scripts/make-install-files.sh`, change `LABEL=MEHMET` to `LABEL=OTHER` only in the `mke2fs` line, rebuild, reinstall and boot the disk.
   <details><summary>What you will see, and why</summary>

   ```
   error: no such device: MEHMET.
   error: unknown filesystem.
   Entering rescue mode...
   grub rescue>
   ```
   boot.img and core.img ran fine, but `search --label MEHMET` found nothing, so GRUB cannot read `/boot/grub` and stops in **rescue mode**. This is the most common real-world GRUB failure (for example after a partition was changed). Type `ls` at the `grub rescue>` prompt to see the disks GRUB can find.
   </details>
3. Remove `rw` from the menu entry in `iso/grub-installed.cfg`, rebuild, reinstall. What does `echo hi > /root/x` say now? Why?
4. Remove `CONFIG_VIRTIO_BLK=y`, rebuild the kernel and the ISO, reinstall and boot the disk with the verbose entry. Read the last lines: `VFS: Unable to mount root fs`. Which step of the boot chain failed?
5. Add a shell command `rm FILE` to `init.c` (system call `unlink()`).

**Next:** Lesson 5: BusyBox, a real shell and 300 Unix commands (planned).
