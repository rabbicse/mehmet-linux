# Part 10: Partitions like Ubuntu

**Goal:** `install vda` makes a disk with a modern partition table (GPT), a separate `/boot`, swap, and an ext4 `/` that fills the disk. At boot, your `init` reads `/etc/fstab`, like Ubuntu.

**Before you start:** finish part 7 of the [main guide](../README.md). You don't need to compile the kernel again: it already knows GPT, ext4 and swap.

## First, the analysis

### What we have and what Ubuntu has

| | Part 7 | Ubuntu | Part 10 |
|---|---|---|---|
| Partition table | MBR (old) | GPT | **GPT** |
| Place for GRUB's `core.img` | hidden gap after the MBR | its own partition | **its own partition** |
| `/boot` | a folder in `/` | a folder, or its own partition | **its own ext4 partition** |
| Swap | none | a file, or its own partition | **its own partition** |
| `/` | ext4, always 64 MiB | ext4, fills the disk | **ext4, fills the disk** |
| Who mounts `/boot` and swap | nobody | systemd reads `/etc/fstab` | **your `init` reads `/etc/fstab`** |

A normal Ubuntu installation uses a swap *file* and keeps `/boot` inside `/`. With its manual partitioning you can choose separate partitions. We do that here, because you learn more from it.

**Not included: UEFI.** Ubuntu on a new PC also has an "EFI" partition. Our system starts with the older BIOS method, which QEMU and virt-manager use by default. UEFI needs another GRUB and more kernel options.

### The new disk

```text
sector 0    sectors 1-33   1 MiB      2 MiB        66 MiB      194 MiB            end
+----------+--------------+----------+------------+-----------+------------------+-------+
| boot.img | GPT:         | 1 "grub" | 2 "boot"   | 3 "swap"  | 4 "root"         | copy  |
| (GRUB,   | the table of | core.img | ext4       |           | ext4             | of    |
|  part 1) | partitions   | 1 MiB    | 64 MiB     | 128 MiB   | the rest         | GPT   |
+----------+--------------+----------+------------+-----------+------------------+-------+
```

### How it starts

1. The BIOS loads sector 0: `boot.img`.
2. `boot.img` loads `core.img` from partition 1.
3. `core.img` looks for the filesystem with the label `MYBOOT` (partition 2) and reads GRUB's menu there.
4. GRUB loads the kernel, with `root=PARTLABEL=root`. The kernel finds the partition named `root` and mounts it as `/`.
5. The kernel starts `/init`. It reads `/etc/fstab`, mounts `/boot` and switches swap on.

### Which files change

| File | Change |
|---|---|
| [install.c](../steps/part-10-disk/applications/installer/install.c) | writes GPT, GRUB, `/boot`, swap and `/` |
| [init.c](../steps/part-10-disk/applications/init/init.c) | reads `/etc/fstab`, new command `disks` |
| [fstab](../steps/part-10-disk/rootfs/fstab) | new: the list of partitions to mount |
| [early.cfg](../steps/part-10-disk/iso/early.cfg), [installed.cfg](../steps/part-10-disk/iso/installed.cfg), [grub.cfg](../steps/part-10-disk/iso/grub.cfg) | the new places of the files |
| [build-rootfs.sh](../steps/part-10-disk/scripts/build-rootfs.sh) | makes two filesystems: `/` and `/boot` |
| [build-iso.sh](../steps/part-10-disk/scripts/build-iso.sh) | GRUB gets the driver for GPT |
| [Makefile](../steps/part-10-disk/Makefile) | only for `make` (part 8): knows the new files |

## Now do it

### Step 10.1: Copy the finished files

All files are ready in `steps/part-10-disk`. One command puts them in the right folders. It replaces your `init.c` and `install.c`, so **if you changed those yourself, keep a copy first.**

If you work in `mehmet-os`:

```bash
cp -r ../tiny-linux/steps/part-10-disk/. .
```

If you work in `tiny-linux`:

```bash
cp -r steps/part-10-disk/. .
```

Prefer to write them yourself? Open each file in the table above and create it with vim, as in rule 3.

### Step 10.2: Build

```bash
bash scripts/build-iso.sh
```

**You should see**, at the end, `All done! The ISO is build/tiny-linux.iso`.

### Step 10.3: Install

This erases the old system on the fake disk `build/disk.img`, with your notes in it. Your real disk is safe.

```bash
bash scripts/run.sh install
```

**Type in Mehmet Linux:**

```text
install vda
```

**You should see:**

![The installer makes four partitions](images/install-gpt.png)

```text
poweroff
```

### Step 10.4: Start it from the hard disk

```bash
bash scripts/run.sh disk
```

**You should see** a new `Swap` line:

```text
Swap   : 127 MiB
Root   : hard disk (ext4), files are kept
```

(The first 4 KiB of the 128 MiB are the swap header, so it shows 127.)

List the partitions, and look into `/boot`:

```text
disks
```

```text
ls /boot
```

**You should see:**

```text
NAME      SIZE       LABEL
vda        512 MiB
vda1         1 MiB  grub
vda2        64 MiB  boot
vda3       128 MiB  swap
vda4       317 MiB  root
```

```text
poweroff
```

### Step 10.5: Check it with Ubuntu's own tool

Ubuntu can read your partition table too:

```bash
sfdisk -l build/disk.img
```

**You should see** `Disklabel type: gpt` and four partitions: `BIOS boot`, `Linux filesystem`, `Linux swap` and `Linux filesystem`.

## How the code works

### `/etc/fstab`: what to mount

```text
# partition       mount point  type  options   dump  pass
PARTLABEL=root    /            ext4  defaults  0     1
PARTLABEL=boot    /boot        ext4  defaults  0     2
PARTLABEL=swap    none         swap  sw        0     0
```

This is the same format as on Ubuntu. Look at yours with `cat /etc/fstab`. Ubuntu writes `UUID=...` (a random number). We use the partition's name, because it is easier to read. Our `init` uses only the first three columns.

### In `init.c`

| Function | What it does |
|---|---|
| `find_part("boot")` | looks in `/sys/class/block` for the partition with that name, and gives `/dev/vda2` |
| `fstab(1)` | at boot: `mount()` for `/boot`, `swapon()` for swap |
| `fstab(0)` | at power off: `swapoff()` and `umount()` |
| `disks()` | lists the disks and partitions |

### In `install.c`

| Function | What it does |
|---|---|
| `set_part()` | fills in one partition: name, type, first and last sector |
| `write_gpt()` | writes the table **twice**: if the start of the disk is damaged, the copy at the end can repair it |
| `crc32()` | a checksum over the table. If one bit is wrong, the table is refused |
| `write_grub()` | writes `boot.img` and `core.img`, and tells each one where the next piece is |
| `make_swap()` | writes the small header that says "this is swap", like `mkswap` |
| `grow_root()` | copies are only 64 MiB, so it asks ext4 to grow until the partition is full |

**To change the sizes,** change the numbers in these lines. `MB` means "sectors in one MiB":

```c
    set_part(1, "grub", TYPE_GRUB,    1 * MB,   2 * MB - 1);
    set_part(2, "boot", TYPE_LINUX,   2 * MB,  66 * MB - 1);
    set_part(3, "swap", TYPE_SWAP,   66 * MB, 194 * MB - 1);
    set_part(4, "root", TYPE_LINUX, 194 * MB, last);
```

Each partition starts where the one before it ends. If you move the swap, also change `128 * MB` and `194 * MB` near the end of `main()`, and the minimum size of the disk (`300 * MB`).

## If something goes wrong

| You see | Reason and fix |
|---|---|
| `Missing file: rootfs/fstab` | Step 10.1 was not done in this folder |
| `install: /dev/vda is too small` | The disk needs at least 300 MiB |
| `Swap : 0 MiB` in the installed system | You started an old installation. Do step 10.3 again |
| `fstab: cannot find PARTLABEL=...` | The name in `rootfs/fstab` and in `install.c` must be the same |
| `Kernel panic ... Unable to mount root fs` | The disk has the old system, or no partition named `root`. Do steps 10.2 and 10.3 again |

## Do you like `make` better?

Step 10.1 also copied a new `Makefile`, because the one of [part 8](../README.md#part-8-optional-the-same-with-make) knows only the files of part 7. The commands are still the same:

| Instead of | you can type |
|---|---|
| `bash scripts/build-iso.sh` | `make iso` |
| `bash scripts/run.sh live` | `make run` |
| `bash scripts/run.sh install` | `make install-run` |
| `bash scripts/run.sh disk` | `make disk-run` |

`make run` and `make install-run` also build what changed. Did you add your own program to the old `Makefile`? Then add it to the new one too.

**Next:** [Part 11: a splash screen](11-splash-screen.md)
