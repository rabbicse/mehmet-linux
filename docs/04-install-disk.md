# Lesson 4: Install on a disk partition, a boot splash screen and a live USB

**Goal:** install Mehmet Linux onto a hard disk the way Ubuntu or Windows are installed: a partition table, a formatted partition, and GRUB in the disk's first sector. Then boot it with no ISO, behind a graphical splash screen, and write the image to a real USB stick.

**Sources:** [`scripts/make-disk.sh`](../scripts/make-disk.sh) (the installer), [`iso/grub.cfg`](../iso/grub.cfg) (menu), [`iso/theme/theme.txt`](../iso/theme/theme.txt) (menu layout), [`scripts/make-splash.py`](../scripts/make-splash.py) (draws the splash picture)

**Time:** about 1.5 hours.

**You need from earlier lessons:** sector 0 and `55 AA` (lesson 1), stage 1 loading stage 2 (lesson 2), GRUB, kernel, initramfs (lesson 3).

---

## Concepts

### 1. Live system vs. installed system

| | Live (lesson 3: ISO / USB) | Installed (this lesson) |
|-|----------------------------|-------------------------|
| Where the files are | inside a read-only image | in a partition you can write to |
| Typical use | try an OS, install it, rescue a PC | daily use |
| Who put GRUB there | `grub-mkrescue` | the installer (`grub-install`, here our script) |

Ubuntu's installer does exactly what our script does: partition the disk, format a partition, copy files, install the bootloader.

### 2. Partitions and the partition table

A disk is just a long row of 512-byte sectors, numbered from 0 (**LBA**, Logical Block Address). A **partition** is a range of sectors used for one purpose, for example one filesystem. The **partition table** lists the partitions.

The classic PC partition table lives *inside the boot sector*: the **MBR** (Master Boot Record). Lesson 1's boot sector had 510 bytes of code. A real MBR shares the sector:

```
 Sector 0 (512 bytes) = MBR
 ┌─────────────────────────────┬──────────────────────────────┬───────┐
 │ boot code                   │ partition table              │ 55 AA │
 │ bytes 0 … 439               │ bytes 446 … 509              │ 510-  │
 │                             │ 4 entries × 16 bytes         │ 511   │
 └─────────────────────────────┴──────────────────────────────┴───────┘
```

Each 16-byte entry says: is it bootable (`0x80`), what type it is (`0x83` = Linux), where it starts (LBA) and how many sectors it has.

(Newer PCs use **GPT**, a bigger partition table that goes with UEFI. The idea is the same; MBR is simpler to read by hand, so we start there.)

### 3. A filesystem

A partition is only raw sectors. A **filesystem** organises them into files and folders: it stores names, sizes, and which sectors belong to which file. Making an empty filesystem is called **formatting**. We use **ext4**, the standard Linux filesystem, and give it the **label** `MEHMET` so it can be found by name.

### 4. How GRUB boots from a disk

A boot sector has only 440 bytes for code: far too small to understand partitions or ext4. So GRUB is split into stages, exactly like our lesson 2 bootloader:

```mermaid
flowchart LR
    B["BIOS"] -->|"loads LBA 0<br/>to 0x7C00"| BI["boot.img<br/>440 bytes, in the MBR"]
    BI -->|"loads LBA 1"| C1["core.img, first sector<br/>(diskboot)"]
    C1 -->|"loads LBA 2 … 66"| C2["core.img, rest<br/>drivers: biosdisk, part_msdos, ext2"]
    C2 -->|"search --label MEHMET<br/>then read files"| P["partition 1<br/>/boot/grub/grub.cfg<br/>/boot/grub/i386-pc/*.mod"]
    P -->|"menu, splash"| K["load vmlinuz +<br/>initramfs, start Linux"]
```

- **`boot.img`** is GRUB's stage 1: like our `stage1.asm`, it only loads the next sector.
- **`core.img`** is like our stage 2, but it also contains small drivers: `biosdisk` (read sectors through the BIOS), `part_msdos` (understand an MBR partition table), `ext2` (read ext2/3/4 files) and `search` (find a partition by its label).
- core.img goes in the **gap** between the MBR and the first partition. That is why partitions usually start at sector 2048 (1 MiB): it leaves room for the bootloader.
- Everything else (the menu, the fonts, the splash picture, more drivers called **modules**, `*.mod`) is read as normal files from the partition.

### 5. The final disk layout

```
 build/mehmet-disk.img (64 MiB)
 LBA 0        ┌─────────────────────────────────────────────┐
              │ MBR: GRUB boot.img + partition table + 55AA │
 LBA 1        ├─────────────────────────────────────────────┤
              │ GRUB core.img (~33 KiB)                      │
 LBA ~67      ├─────────────────────────────────────────────┤
              │ empty gap                                    │
 LBA 2048     ├─────────────────────────────────────────────┤  ← partition 1 (ext4, "MEHMET")
              │ /boot/vmlinuz                                │
              │ /boot/initramfs.cpio.gz                      │
              │ /boot/grub/grub.cfg       menu               │
              │ /boot/grub/fonts/         font               │
              │ /boot/grub/themes/mehmet/ splash + layout    │
              │ /boot/grub/i386-pc/       GRUB modules       │
 LBA 131071   └─────────────────────────────────────────────┘
```

### 6. Doing it without root

The normal tools (`mount`, `grub-install /dev/sdX`) need administrator rights, because they work on real devices. Our disk is a *file*, so we use tools that can work on a file directly. That also shows you each step that `grub-install` hides:

| Normal installer step | Needs root | Our replacement |
|-----------------------|------------|-----------------|
| `fdisk /dev/sda` | yes | `sfdisk build/mehmet-disk.img` |
| `mkfs.ext4 /dev/sda1`, `mount`, `cp` | yes | `mke2fs -d folder -E offset=…`: format *and* fill from a folder |
| `grub-install /dev/sda` | yes | `grub-mkimage` (make core.img) + two `dd` commands (write boot.img and core.img) |

---

## Steps

### Step 1: Read the installer script

**Do:** open [`scripts/make-disk.sh`](../scripts/make-disk.sh). It has 5 numbered parts; this lesson follows them.

### Step 2: Run it

The kernel and initramfs from lesson 3 must exist (`make iso` built them).

**Do:**

```
make disk
```

**You should see:**

```
./scripts/make-disk.sh
OK: installed disk -> build/mehmet-disk.img
Device                 Boot Start    End Sectors Size Id Type
build/mehmet-disk.img1 *     2048 131071  129024  63M 83 Linux
```

**What happened**, part by part:

**Part 1: the files of the partition.** The script copies everything that must be *inside* the partition into a folder, `build/diskroot/`: the kernel, the initramfs, the GRUB menu, font, theme, and GRUB's modules from `/usr/lib/grub/i386-pc/`.

**Part 2: core.img.** `grub-mkimage` builds GRUB's stage 2 with exactly 5 modules built in. It also embeds a tiny start-up script (`build/grub-early.cfg`):

```
search --no-floppy --label MEHMET --set=root
set prefix=($root)/boot/grub
```

meaning: "find the partition labelled MEHMET, and from now on read files from its `/boot/grub`". Searching by label works no matter which disk number the BIOS gives our disk.

**Part 3: the partition table.** `truncate` creates a 64 MiB file full of zeros: an empty "disk". Then `sfdisk` writes the partition table:

```
label: dos
start=2048, type=83, bootable
```

`dos` = MBR format; one partition starting at sector 2048, type `83` (Linux), marked bootable, up to the end of the disk.

**Part 4: format the partition.** `mke2fs -t ext4 -L MEHMET -d build/diskroot -E offset=1048576` creates an ext4 filesystem labelled MEHMET and copies the folder into it. `offset=1048576` (2048 × 512 bytes) tells it the partition starts 1 MiB into the file.

**Part 5: install GRUB.** Two `dd` commands, which copy bytes into a file at a given position:

1. `boot.img` → sector 0, but **only the first 440 bytes**. Bytes 440–511 hold the partition table we just wrote and the `55 AA` signature; overwriting them would destroy the partition table.
2. `core.img` → sector 1 onwards (`seek=1`).

`conv=notrunc` means "write into the file, don't cut it short".

**If it goes wrong:** `cp: cannot stat 'build/kernel/arch/x86/boot/bzImage'` → run `make iso` (lesson 3) first.

### Step 3: Look at the MBR yourself

**Do:**

```
xxd -s 446 -l 66 build/mehmet-disk.img
```

**You should see:**

```
000001be: 8020 2100 8328 2008 0008 0000 00f8 0100  . !..( .........
000001ce: 0000 0000 0000 0000 0000 0000 0000 0000  ................
000001de: 0000 0000 0000 0000 0000 0000 0000 0000  ................
000001ee: 0000 0000 0000 0000 0000 0000 0000 0000  ................
000001fe: 55aa                                     U.
```

**What happened:** byte 446 (`0x1BE`) is the first partition entry. Decode it:

| Bytes | Value | Meaning |
|-------|-------|---------|
| `80` | 0x80 | bootable |
| `20 21 00` | – | start in old CHS format (ignored today) |
| `83` | 0x83 | type: Linux |
| `28 20 08` | – | end in CHS format (ignored) |
| `00 08 00 00` | 0x00000800 = **2048** | first sector (little-endian, as in lesson 1) |
| `00 f8 01 00` | 0x0001F800 = **129024** | number of sectors = 63 MiB |

The other three entries are empty, and the sector ends with `55 aa`.

### Step 4: Look inside the partition (without mounting it)

**Do:**

```
debugfs -R "ls -l /boot/grub" "build/mehmet-disk.img?offset=1048576"
```

**You should see:**

```
     15   40777 (2)      0      0    4096 17-Dec-2026 01:09 fonts
     17  100777 (1)      0      0    1474 17-Dec-2026 01:09 grub.cfg
     18   40777 (2)      0      0    8192 17-Dec-2026 01:09 i386-pc
    325   40777 (2)      0      0    4096 17-Dec-2026 01:09 themes
```

**What happened:** `debugfs` is the ext2/3/4 debugger. It reads the filesystem directly from the file (starting at the partition's offset), so it needs no mount and no root.

### Step 5: Boot the installed disk

**Do:**

```
make disk-run
```

**You should see:** the GRUB splash screen, then the same Mehmet Linux screen as in lesson 3. This time there is no ISO: QEMU has only a hard disk.

**What happened:** BIOS → `boot.img` (LBA 0) → `core.img` (LBA 1…) → `search --label MEHMET` → `grub.cfg` from the ext4 partition → menu → kernel + initramfs → `/init`. Each arrow is one of the stages from concept 4.

### Step 6: The splash screen

**Do:** look at the menu while it waits. Press the arrow keys to move, but don't press Enter yet.

**What happened:** a GRUB menu can be plain text or graphical. The graphical one is three ingredients, all in the partition (and in the ISO):

| File | Role |
|------|------|
| [`iso/grub.cfg`](../iso/grub.cfg) (top part) | switch the screen to graphics mode and load the theme |
| [`iso/theme/splash.png`](../iso/theme/splash.png) | the background picture, 1024×768 |
| [`iso/theme/theme.txt`](../iso/theme/theme.txt) | where to draw the menu, the help text and the countdown, and in which colours |

Read the top of `grub.cfg`:

```
insmod all_video      # video drivers (VESA/VBE: ask the graphics card's BIOS for a mode)
insmod gfxterm        # a terminal that draws on a graphics screen
insmod png            # to read the picture
if loadfont $prefix/fonts/unicode.pf2 ; then     # graphics mode has no built-in letters
    set gfxmode=1024x768,800x600,auto            # try these resolutions in order
    terminal_output gfxterm
    set theme=$prefix/themes/mehmet/theme.txt
fi
set gfxpayload=text
```

- `insmod` loads a GRUB module from `/boot/grub/i386-pc/` (that is why the installer copied them).
- The `if` is a safety net: if anything fails, GRUB keeps the text menu and the computer still boots.
- **`set gfxpayload=text`** is important: our kernel has only the 80×25 VGA *text* console (no graphics driver). This line puts the screen back into text mode before Linux starts. Without it, the Linux screen would stay black.

The picture is drawn by [`scripts/make-splash.py`](../scripts/make-splash.py) using the **same pixel font** as the banner in `init.c`, so the splash and the boot screen match. GRUB can only read simple PNGs (8-bit RGB, not interlaced), which is what the script saves.

### Step 7: Change the splash screen

**Do:** in `scripts/make-splash.py`, change the subtitle text or the colours in `WORDS`. Then run each command:

```
make splash
```

```
make iso disk
```

```
make disk-run
```

**You should see:** your new splash picture.

**What happened:** `make splash` drew a new `iso/theme/splash.png`. The Makefile knows that the ISO and the disk depend on that file, so `make iso disk` rebuilt both. (If `make splash` says `No module named 'PIL'`, install `python3-pil`.)

### Step 8: Boot it in virt-manager, as an installed machine

**Do:**

```
make vm-disk
```

**You should see:** `OK: VM 'mehmet-linux-disk' created and started from the installed disk.` Open virt-manager: the VM `mehmet-linux-disk` shows the splash, then Mehmet Linux.

**What happened:** [`scripts/vm.sh`](../scripts/vm.sh) created a VM with one writable virtio hard disk (`build/mehmet-disk.img`), no CD drive and no ISO, like a PC with an installed OS. `reboot` and `poweroff` work as in lesson 3. To remove the VM (the disk file stays):

```
./scripts/vm.sh delete-disk
```

**If it goes wrong:** after you rebuild the disk with `make disk`, restart the VM to use the new file.

### Step 9: Make a live USB stick (real hardware)

The ISO from lesson 3 is a **hybrid image**: written byte for byte onto a USB stick, it boots as a live USB.

**Do:**

```
make usb
```

It prints the steps; it never writes to a device itself. With the mouse:

1. Plug in a USB stick. **Everything on it will be erased.**
2. Open the app **Disks** (gnome-disk-utility).
3. Select the USB stick on the left. Check the name and size carefully: it must be the stick, not your computer's disk.
4. Click the **⋮** menu (top right) → **Restore Disk Image…**
5. Choose `build/mehmet-linux.iso` → **Start Restoring…** → confirm.

Or in a terminal, where `/dev/sdX` is your stick (find it with `lsblk`; a wrong letter can erase your main disk):

```
sudo dd if=build/mehmet-linux.iso of=/dev/sdX bs=4M status=progress conv=fsync
```

Then restart the PC, open its boot menu (often F12, F11 or Esc while it starts) and choose the USB stick.

**If it goes wrong:** the stick is not listed, or the PC says "no bootable device" → our image boots only with **Legacy / CSM (BIOS)** firmware. Many PCs from 2020 onwards are UEFI-only, or have CSM switched off in the firmware settings. UEFI support is a planned lesson.

### Step 10: Test it

**Do:**

```
make test
```

**You should see:** six `PASS` lines. The last one boots `build/mehmet-disk.img` as the only disk.

---

## One honest limitation

After boot, the system still runs **from RAM** (the initramfs), exactly like a live USB. GRUB *reads* the kernel and initramfs from the ext4 partition, but the kernel itself cannot read the disk yet: our tiny kernel has no disk drivers (`CONFIG_BLOCK`, `VIRTIO_BLK`, `EXT4_FS`). Real distributions do one more step: the initramfs finds the root partition, **mounts** it and switches to it (`switch_root`). Then changes are saved on the disk. That is a future lesson.

## Checkpoint

<details><summary>1. Why does the partition start at sector 2048 instead of sector 1?</summary>

The gap before it (1 MiB) holds GRUB's core.img, which is too big for the 440 bytes of the MBR. It also keeps partitions aligned to 1 MiB, which is faster on SSDs.
</details>

<details><summary>2. Why does the script copy only 440 bytes of boot.img to sector 0?</summary>

Bytes 440–511 of sector 0 hold the disk signature, the partition table and `55 AA`. Copying all 512 bytes would wipe the partition table.
</details>

<details><summary>3. How does GRUB's core.img find the right partition?</summary>

With `search --label MEHMET`: it looks at every partition for an ext4 filesystem with that label, then sets `prefix` to its `/boot/grub`.
</details>

<details><summary>4. What would happen without <code>set gfxpayload=text</code>?</summary>

The screen would stay in graphics mode when Linux starts. Our kernel only has a text-mode console driver, so nothing would be visible (output still goes to the serial port).
</details>

<details><summary>5. Is this system "installed" in the full sense?</summary>

Partly. The disk, partition table, filesystem and bootloader are real. But Linux runs from RAM and never mounts the partition as `/`, so nothing is saved between boots.
</details>

## Exercises

1. Change `SIZE_MB` in `make-disk.sh` to 128. Rebuild and check with `sfdisk -l build/mehmet-disk.img`.
2. Break the label on a copy of the disk and boot it:
   ```
   cp build/mehmet-disk.img build/bad.img
   ```
   ```
   e2label "build/bad.img?offset=1048576" OTHER
   ```
   ```
   qemu-system-x86_64 -m 256M -drive file=build/bad.img,format=raw,if=virtio
   ```
   <details><summary>What you will see, and why</summary>

   ```
   error: no such device: MEHMET.
   error: unknown filesystem.
   Entering rescue mode...
   grub rescue>
   ```
   boot.img and core.img ran fine, but `search --label MEHMET` found nothing, so core.img cannot read `/boot/grub` and stops in **rescue mode**. This is the most common real-world GRUB failure (for example after a partition was changed). Type `ls` at the `grub rescue>` prompt to list the disks and partitions GRUB can see.
   </details>
3. Change `set timeout=5` in `iso/grub.cfg` to `-1`. What happens? (GRUB waits forever.)
4. In `theme.txt`, change `selected_item_color` and move the menu with `top`.
5. Comment out the `dd` line that writes `core.img`. What does the BIOS screen show?

**Next:** Lesson 5: BusyBox, a real shell and 300 Unix commands (planned).
