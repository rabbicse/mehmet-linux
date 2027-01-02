# Linux by Hand, Part 5: Install It on a Disk

### Write your own installer: a modern partition table, GRUB, swap, and a system that finally remembers your files.

![Your own Linux gets its own disk](images/01-cover.png)

*Your own Linux gets its own disk*

"Install now." You click the button, a bar moves, and some minutes later you have a new system.

**What did the installer do in that time?** It feels like a complicated secret. But an installer has only two jobs: it divides the disk, and it copies files.

Our Linux by Hand still forgets everything when you switch it off, because it lives in memory. Today, it gets a home. By the end of this part, you will have:

- your own **installer**, about 200 lines of C
- a disk with a modern **partition table**, like on Ubuntu
- **GRUB** on that disk, so it starts without the ISO
- **swap**, extra space for when the memory is full
- a file that is **still there** after you switch off

You need the folder `~/my-linux` from Part 4, and about an hour. New here? Start with [Part 1](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-1-become-process-number-1-51fb10449de3).

**Is it safe?** Yes, if you stay in QEMU. The "disk" is an ordinary file, `disk.img`. Our installer erases a disk without mercy, so I built in two safety belts. It asks before it starts, and our kernel gets only one disk driver: the one for the virtual disks of QEMU. **It cannot even see the disk of a real PC.**

## What is on a disk?

A new disk is only a long row of small boxes. Each box is a **sector** of 512 bytes, and they are numbered from 0. There are no files and no folders. Someone has to bring order into it.

The first step is to divide the disk into **partitions**. A table at the beginning of the disk says where each one starts and ends. Old PCs used a table from 1983, the MBR. Ubuntu uses its successor, the **GPT**, and so do we.

![The disk that your installer makes](images/02-disk-layout.png)

*The disk that your installer makes*

Why four partitions, and not just one?

- **`grub`:** the second stage of GRUB. In Part 1, you saw that 512 bytes are not enough. This is the place where the rest lives.
- **`boot`:** the kernel and the menu. GRUB reads them from here.
- **`swap`:** empty space. When the memory is full, the kernel can move things here that nobody is using at the moment.
- **`root`:** your system and your files. It gets all the rest of the disk.

A normal Ubuntu often puts `/boot` and swap into the big partition, as a folder and a file. Separate partitions are possible there, too. For learning they are better, because you can see each piece.

## What you build today

Stay in the same folder as before. If your terminal is new, type `cd ~/my-linux` first.

```
my-linux/
├── my.config            you add lines      (Step 1)
├── install.c            you type this      (Step 2)
├── disks.c              you type this      (Step 3)
├── init.c               you add lines      (Step 3)
├── fstab                you type this      (Step 4)
├── early.cfg            you type this      (Step 4)
├── installed.cfg        you type this      (Step 4)
├── build.sh             you replace this   (Step 5)
├── disk-root/           the files for the partition "root"
├── disk-boot/           the files for the partition "boot"
├── disk.img             the virtual hard disk
└── ...                  the other files from Parts 1 to 4
```

The line above each box tells you what to do with it, as always: **📄 New file**, **♻️ Replace the file**, **➕ Add to the end**, **🔎 Find this line** (in `nano`, search with Ctrl+W), **▶️ Run in the terminal** of your Ubuntu, or **⌨️ Type in Linux by Hand**, which is the QEMU window.

## Step 1: Teach the kernel about disks

**➕ Add to the end of: `~/my-linux/my.config`**

```
# the virtual hard disk of QEMU: vda
CONFIG_BLOCK=y
CONFIG_BLK_DEV=y
CONFIG_VIRTIO_MENU=y
CONFIG_VIRTIO_PCI=y
CONFIG_VIRTIO_BLK=y
# the CD drive: sr0
CONFIG_SCSI=y
CONFIG_BLK_DEV_SR=y
CONFIG_ATA=y
CONFIG_ATA_PIIX=y
# partitions, file systems and swap
CONFIG_EFI_PARTITION=y
CONFIG_EXT4_FS=y
CONFIG_ISO9660_FS=y
CONFIG_SWAP=y
```

A **file system** is the order inside a partition: which file is where, and what is its name. `ext4` is the one that Ubuntu uses on disks. `iso9660` is the one on CDs.

**▶️ Run in the terminal:**

```
bash build-kernel.sh
```

My kernel has 1.9 MB now. The biggest new piece is the driver for ext4, the file system.

## Step 2: Write the installer

This is the longest file of the series. **You do not need to understand every line today.** Copy it, and then we walk through it together. As in Part 2, it is easiest to start at the bottom, with `main`.

**📄 New file: `~/my-linux/install.c`**

```
/* install.c: put Linux by Hand on a hard disk. Usage: install vda
 * EVERYTHING ON THAT DISK IS ERASED. */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <linux/fs.h>

#define MB 2048ULL              /* 1 MB = 2048 sectors of 512 bytes */
#define GROW_EXT4 _IOW('f', 16, uint64_t)   /* "make this ext4 bigger" */

/* where the partitions start */
#define GRUB_START    (1 * MB)
#define BOOT_START    (2 * MB)
#define SWAP_START   (34 * MB)
#define ROOT_START  (162 * MB)

/* the partition table (GPT), exactly as it is on the disk */
struct header {
    char     signature[8];
    uint32_t revision, size, checksum, zero;
    uint64_t here, copy, first_usable, last_usable;
    uint8_t  id[16];
    uint64_t table;
    uint32_t entries, entry_size, table_checksum;
} __attribute__((packed));

struct entry {
    uint8_t  type[16], id[16];
    uint64_t first, last, flags;
    uint16_t name[36];
} __attribute__((packed));

/* what a partition is for: these 16 bytes are the same on all computers */
#define FOR_GRUB  "Hah!IdontNeedEFI"
#define FOR_LINUX "\xAF\x3D\xC6\x0F\x83\x84\x72\x47\x8E\x79\x3D\x69\xD8\x47\x7D\xE4"
#define FOR_SWAP  "\x6D\xFD\x57\x06\xAB\xA4\xC4\x43\x84\xE5\x09\x33\xC8\x4B\x4F\x4F"

static struct entry table[128];
static int disk;

static void stop(const char *what)
{
    printf("install: %s: %s\n", what, strerror(errno));
    exit(1);
}

/* write some bytes to the disk, beginning at a sector */
static void put(const void *data, size_t size, uint64_t sector)
{
    if (pwrite(disk, data, size, sector * 512) != (ssize_t)size)
        stop("cannot write to the disk");
}

/* copy a file from the folder "install" of the CD to the disk */
static void copy(const char *name, uint64_t sector)
{
    static char buffer[1 << 20];
    char path[100];
    ssize_t n;
    int file;

    snprintf(path, sizeof path, "/cdrom/install/%s", name);
    file = open(path, O_RDONLY);
    if (file < 0)
        stop(path);
    while ((n = read(file, buffer, sizeof buffer)) > 0) {
        put(buffer, n, sector);
        sector += n / 512;
    }
    if (n < 0)
        stop(path);
    close(file);
}

/* CRC32: a checksum. With a wrong one, nobody believes the table. */
static uint32_t checksum(const void *data, size_t size)
{
    const uint8_t *byte = data;
    uint32_t sum = 0xFFFFFFFF;

    while (size--) {
        sum ^= *byte++;
        for (int i = 0; i < 8; i++)
            sum = sum >> 1 ^ (sum & 1 ? 0xEDB88320 : 0);
    }
    return ~sum;
}

/* every disk and every partition has its own random ID */
static void random_id(uint8_t *id)
{
    if (getrandom(id, 16, 0) != 16)
        stop("no random numbers");
}

static void add_partition(int number, const char *name, const char *type,
                          uint64_t start, uint64_t end)
{
    struct entry *e = &table[number - 1];

    memcpy(e->type, type, 16);
    random_id(e->id);
    e->first = start;
    e->last = end - 1;
    for (int i = 0; name[i]; i++)
        e->name[i] = name[i];
    printf("   %d  %s  %5llu MB\n", number, name,
           (unsigned long long)((end - start) / MB));
}

/* The table is written twice: at the beginning and at the end. */
static void write_table(uint64_t sectors)
{
    struct header h = {
        .signature = "EFI PART", .revision = 0x10000, .size = sizeof h,
        .first_usable = 34, .last_usable = sectors - 34,
        .entries = 128, .entry_size = sizeof table[0],
    };

    random_id(h.id);
    h.table_checksum = checksum(table, sizeof table);
    for (int second = 0; second < 2; second++) {
        h.here  = second ? sectors - 1 : 1;
        h.copy  = second ? 1 : sectors - 1;
        h.table = second ? sectors - 33 : 2;
        h.checksum = 0;
        h.checksum = checksum(&h, sizeof h);
        put(table, sizeof table, h.table);
        put(&h, sizeof h, h.here);
    }
}

/* stage 1 of GRUB goes into sector 0, stage 2 into the partition "grub" */
static void write_grub(uint64_t sectors)
{
    uint8_t boot[512] = { 0 };
    uint64_t stage2 = GRUB_START, rest = GRUB_START + 1;
    uint32_t one = 1, all = sectors - 1;
    int file = open("/cdrom/install/stage1.img", O_RDONLY);

    if (file < 0 || read(file, boot, 440) != 440)
        stop("stage1.img");
    close(file);
    memcpy(boot + 0x5C, &stage2, 8);    /* tell stage 1 where stage 2 is */
    boot[450] = 0xEE;                   /* for old programs: "disk is full" */
    memcpy(boot + 454, &one, 4);
    memcpy(boot + 458, &all, 4);
    boot[510] = 0x55;                   /* you know these two bytes! */
    boot[511] = 0xAA;
    put(boot, 512, 0);

    copy("stage2.img", stage2);
    if (pwrite(disk, &rest, 8, stage2 * 512 + 0x1F4) != 8)
        stop("stage2.img");             /* and where stage 2 goes on */
}

/* root.img is small: make it as big as the partition */
static void grow_root(const char *partition, uint64_t sectors)
{
    uint64_t blocks = sectors / 8;      /* 1 block = 4096 bytes */
    int folder;

    mkdir("/target", 0755);
    if (mount(partition, "/target", "ext4", 0, NULL) < 0)
        stop(partition);
    folder = open("/target", O_RDONLY);
    if (folder < 0 || ioctl(folder, GROW_EXT4, &blocks) < 0)
        stop("cannot make / bigger");
    close(folder);
    umount("/target");
}

int main(int count, char **word)
{
    char device[32], partition[40], answer[16] = "";
    uint64_t size, sectors, end;

    setvbuf(stdout, NULL, _IONBF, 0);   /* show every message at once */
    if (count != 2) {
        printf("Usage: install DISK     for example: install vda\n");
        return 1;
    }
    mkdir("/cdrom", 0755);
    if (mount("/dev/sr0", "/cdrom", "iso9660", MS_RDONLY, NULL) < 0
        && errno != EBUSY)              /* busy = it is there already */
        stop("cannot read the CD");

    snprintf(device, sizeof device, "/dev/%s", word[1]);
    disk = open(device, O_RDWR | O_EXCL);
    if (disk < 0 || ioctl(disk, BLKGETSIZE64, &size) < 0)
        stop(device);
    sectors = size / 512;
    if (sectors < 300 * MB) {
        printf("install: %s is too small. It needs 300 MB.\n", device);
        return 1;
    }

    printf("Everything on %s will be erased.\nType yes to go on: ", device);
    if (!fgets(answer, sizeof answer, stdin) || strcmp(answer, "yes\n")) {
        printf("Nothing was changed.\n");
        return 1;
    }

    printf("1. Writing the partition table\n");
    end = (sectors - 34) / MB * MB;
    add_partition(1, "grub", FOR_GRUB,  GRUB_START, BOOT_START);
    add_partition(2, "boot", FOR_LINUX, BOOT_START, SWAP_START);
    add_partition(3, "swap", FOR_SWAP,  SWAP_START, ROOT_START);
    add_partition(4, "root", FOR_LINUX, ROOT_START, end);
    write_table(sectors);

    printf("2. Writing GRUB\n");
    write_grub(sectors);
    printf("3. Copying the kernel to boot\n");
    copy("boot.img", BOOT_START);
    printf("4. Preparing swap\n");
    copy("swap.img", SWAP_START);
    printf("5. Copying the system to root\n");
    copy("root.img", ROOT_START);

    if (fsync(disk) < 0 || ioctl(disk, BLKRRPART) < 0)
        stop("cannot read the new table");
    close(disk);
    snprintf(partition, sizeof partition, "%s4", device);
    grow_root(partition, end - ROOT_START);

    umount("/cdrom");
    sync();
    printf("Done! Type poweroff, and start from the disk.\n");
    return 0;
}
```

### The five steps, in `main`

First, the installer looks at the disk and asks you. Only the exact word `yes` lets it go on. Then it works through its list, and each line in the list is one part of the picture above:

1. **`write_table`** writes the partition table. It writes it **twice**, at the beginning and at the end of the disk. If one of them breaks, the other one can save you.
2. **`write_grub`** writes both stages of GRUB. The first stage goes into sector 0, and it ends with `55 AA`, like your own boot sector from Part 1. Then the installer writes a number into it: the sector where the second stage begins. That is all the first stage needs to know.
3. **`copy`** puts three finished pieces into the other partitions. We prepare them on Ubuntu, in Step 5.
4. **`BLKRRPART`** asks the kernel to read the new table. At this moment, `/dev/vda1` to `/dev/vda4` appear.
5. **`grow_root`** makes the last file system as big as its partition, because we do not know before how big your disk is.

And my favourite detail: the type of the first partition is 16 bytes long, and the authors of GRUB chose the letters **`Hah!IdontNeedEFI`**. It is on every PC that uses GRUB in this way.

## Step 3: Use the partitions at every start

The installed system must find its partitions again. On Ubuntu, a small text file, `/etc/fstab`, says what belongs where. Our PID 1 will read it, too. This code gets its own file, so that `init.c` stays easy to read.

**📄 New file: `~/my-linux/disks.c`**

```
/* disks.c: find, mount and list the partitions */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/swap.h>

/* The kernel shows the name of a partition in a file in /sys. */
static void get_label(const char *name, char *label)
{
    char path[300], line[128];
    FILE *file;

    label[0] = '\0';
    snprintf(path, sizeof path, "/sys/class/block/%s/uevent", name);
    file = fopen(path, "r");
    while (file && fgets(line, sizeof line, file))
        sscanf(line, "PARTNAME=%63s", label);
    if (file)
        fclose(file);
}

/* disks: list all disks and partitions */
void list_disks(void)
{
    struct dirent **entry;
    int count = scandir("/sys/class/block", &entry, NULL, alphasort);

    for (int i = 0; i < count; i++) {
        char *name = entry[i]->d_name, path[300], label[64];
        unsigned long long sectors = 0;
        FILE *file;

        snprintf(path, sizeof path, "/sys/class/block/%s/size", name);
        file = fopen(path, "r");
        if (file) {
            if (fscanf(file, "%llu", &sectors) == 1 && sectors > 0) {
                get_label(name, label);
                printf("%-5s %6llu MB  %s\n", name, sectors / 2048, label);
            }
            fclose(file);
        }
        free(entry[i]);
    }
}

/* "boot" -> "/dev/vda2" */
static int find_partition(const char *wanted, char *device, size_t size)
{
    DIR *folder = opendir("/sys/class/block");
    struct dirent *entry;
    char label[64];
    int found = 0;

    while (folder && !found && (entry = readdir(folder))) {
        get_label(entry->d_name, label);
        if (!strcmp(label, wanted)) {
            snprintf(device, size, "/dev/%s", entry->d_name);
            found = 1;
        }
    }
    if (folder)
        closedir(folder);
    return found;
}

/* go through /etc/fstab: start = 1 at the start, 0 at power off */
static void read_fstab(int start)
{
    char line[256], what[64], where[64], type[16], device[300];
    FILE *file = fopen("/etc/fstab", "r");
    int bad;

    if (!file)
        return;                         /* the live system has none */
    while (fgets(line, sizeof line, file)) {
        if (sscanf(line, "PARTLABEL=%63s %63s %15s", what, where, type) != 3)
            continue;
        if (!strcmp(where, "/"))        /* the kernel did this one */
            continue;
        if (!find_partition(what, device, sizeof device)) {
            printf("fstab: there is no partition %s\n", what);
            continue;
        }
        printf("%s %s\n", start ? "Starting" : "Stopping", what);
        if (!strcmp(type, "swap"))
            bad = start ? swapon(device, 0) : swapoff(device);
        else
            bad = start ? mount(device, where, type, 0, NULL) : umount(where);
        if (bad)
            printf("fstab: %s: %s\n", what, strerror(errno));
    }
    fclose(file);
}

void mount_disks(void)
{
    read_fstab(1);
}

void unmount_disks(void)
{
    read_fstab(0);
    mount(NULL, "/", NULL, MS_REMOUNT | MS_RDONLY, NULL);   /* lock "/" */
}
```

Now tell `init.c` about it. There are five small changes, from the top to the bottom.

**1. The names of the new functions:**

**🔎 Find this line in: `~/my-linux/init.c`**

```
#include <sys/wait.h>
```

**➕ Add below it:**

```

void list_disks(void);          /* these three are in disks.c */
void mount_disks(void);
void unmount_disks(void);
```

**2. The size of swap, for the command `info`:**

**🔎 Find this line in: `~/my-linux/init.c`**

```
    printf("Running: for %ld seconds\n", mem.uptime);
```

**➕ Add below it:**

```
    printf("Swap   : %lu MB\n", mem.totalswap * mem.mem_unit >> 20);
```

**3. Before the computer switches off,** everything must be written to the disk, and the partitions must be closed:

**🔎 Find this line in: `~/my-linux/init.c`**

```
    sync();                                 /* save everything first */
```

**➕ Add below it:**

```
    unmount_disks();
```

**4. At the start,** right after the three lines from Part 3:

**🔎 Find this line in: `~/my-linux/init.c`**

```
    mount("sys",  "/sys",  "sysfs",    0, NULL);
```

**➕ Add below it:**

```
    mount_disks();
```

**5. A new command, `disks`:**

**🔎 Find this line in: `~/my-linux/init.c`**

```
            info();
```

**➕ Add below it:**

```
        else if (!strcmp(word[0], "disks"))
            list_disks();
```

**✅ New in your folder:** `install.c` and `disks.c`.

## Step 4: Three small text files

**The list of partitions.** `none` means that swap does not belong to a folder. The numbers at the end are for programs that we do not have. I kept them, because the file looks like this on every Linux.

**📄 New file: `~/my-linux/fstab`**

```
# partition       folder   type   options    dump  check
PARTLABEL=root    /        ext4   defaults   0     1
PARTLABEL=boot    /boot    ext4   defaults   0     2
PARTLABEL=swap    none     swap   sw         0     0
```

**A note for GRUB.** The second stage must know where to find its menu. It looks for the partition with the label `LBHBOOT`.

**📄 New file: `~/my-linux/early.cfg`**

```
search --no-floppy --label LBHBOOT --set=root
set prefix=($root)/grub
```

**The menu of the installed system.**

**📄 New file: `~/my-linux/installed.cfg`**

```
set timeout=3
set default=0

menuentry "Linux by Hand (installed)" {
    linux /vmlinuz root=PARTLABEL=root rw rootwait init=/init quiet
}
```

Compare it with the menu from Part 4. **There is no `initrd` line.** The live system brings its files into memory. The installed system has them on the disk, and `root=PARTLABEL=root` tells the kernel in which partition. This one line is the difference between a system that forgets and a system that remembers.

**✅ New in your folder:** `fstab`, `early.cfg` and `installed.cfg`.

## Step 5: Prepare the pieces and build

The installer only copies. So the build script has to prepare what it copies, and put it on the CD.

**♻️ Replace the file: `~/my-linux/build.sh`**

```
#!/bin/bash
# build.sh: build the live system, the installed system and the ISO
set -e                  # stop at the first error
cd ~/my-linux
mkdir -p system/bin system/dev system/proc system/sys system/root system/boot

echo "1. Compiling the programs"
gcc -static -O2 -s -Wall -o system/init init.c disks.c
gcc -static -O2 -s -Wall -o system/bin/install install.c
gcc -static -O2 -s -Wall -o system/bin/ls ls.c
gcc -static -O2 -s -Wall -o system/bin/hello hello.c
CGO_ENABLED=0 go build -ldflags="-s -w" -o system/bin/hello-go hello.go
rustc -O -C target-feature=+crt-static -C strip=symbols -o system/bin/hello-rust hello.rs
cp hello.py system/bin/hello-py
chmod +x system/bin/hello-py

echo "2. Packing the live system"
(
    ./gen_init_cpio files.list
    cd system
    find . | cpio -o -H newc -R 0:0 --quiet
) | gzip > initramfs.gz

echo "3. Filling the partitions of the installed system"
rm -rf disk-root disk-boot iso
mkdir -p iso/install disk-boot/grub
cp -a system disk-root                  # root: the same files as the live system
rm disk-root/bin/install                # but without the installer
mkdir -p disk-root/etc
cp fstab disk-root/etc/
cp vmlinuz disk-boot/                   # boot: the kernel and GRUB
cp installed.cfg disk-boot/grub/grub.cfg
cp -r /usr/lib/grub/i386-pc disk-boot/grub/
mke2fs -q -t ext4 -b 4096 -L LBHROOT -d disk-root iso/install/root.img 80M
mke2fs -q -t ext4 -b 4096 -L LBHBOOT -d disk-boot iso/install/boot.img 32M
truncate -s 128M swap.tmp               # swap: only its first 4096 bytes
mkswap -q swap.tmp
head -c 4096 swap.tmp > iso/install/swap.img
rm swap.tmp

echo "4. Preparing GRUB for the disk"
cp /usr/lib/grub/i386-pc/boot.img iso/install/stage1.img
grub-mkimage -O i386-pc -o iso/install/stage2.img -c early.cfg -p /grub \
    biosdisk part_gpt ext2 search search_label

echo "5. Making the ISO"
mkdir -p iso/boot/grub
cp vmlinuz initramfs.gz iso/boot/
cp grub.cfg iso/boot/grub/
grub-mkrescue -o linux-by-hand.iso iso 2> iso.log

echo "The ISO is ready: linux-by-hand.iso"
```

Three new tools do the work:

- **`mke2fs`** makes an ext4 file system. With `-d`, it also fills it with the files from a folder. The result is one file that contains a whole partition.
- **`mkswap`** prepares swap. Only the first 4096 bytes are important, because the rest is empty space.
- **`grub-mkimage`** builds the second stage of GRUB with exactly the drivers that it needs: read a disk, understand GPT, and read `ext4` (GRUB calls it `ext2`, for all versions).

Note that the live system and the installed system come from the **same folder**, `system`. If you add a program, it is in both.

**▶️ Run in the terminal:**

```
bash build.sh
```

## Step 6: Install it

First, buy a new disk. It is free, and it takes no time. This command makes a file of 1 GB, and the file needs almost no space on your real disk until something is written into it.

**▶️ Run in the terminal:**

```
truncate -s 1G disk.img
```

Now start a PC with this disk and with your CD. `-boot d` means: start from the CD.

**▶️ Run in the terminal:**

```
qemu-system-x86_64 -m 512M -drive format=raw,if=virtio,file=disk.img \
  -cdrom linux-by-hand.iso -boot d
```

Look around before you install.

**⌨️ Type in Linux by Hand:**

```
disks
```

There is `vda`, your empty disk, and `sr0`, the CD. Now start your installer. When it asks, type `yes`.

**⌨️ Type in Linux by Hand:**

```
install vda
yes
disks
```

![Your own installer at work](images/03-install.png)

*Your own installer at work*

**You just did what the button "Install now" does.** The empty disk has four partitions now, and each of them has its name.

**⌨️ Type in Linux by Hand:**

```
poweroff
```

## Step 7: Start it from its own disk

Take the CD out of the drive. The new command has no `-cdrom`, no `-kernel` and no `-initrd`. The virtual PC has **only the disk**, and everything on it was written by your installer.

**▶️ Run in the terminal:**

```
qemu-system-x86_64 -m 512M -drive format=raw,if=virtio,file=disk.img
```

The menu of GRUB appears, now from the disk. Then your prompt comes. Leave a message for yourself.

**⌨️ Type in Linux by Hand:**

```
info
ls /boot
write /root/note.txt I am still here
poweroff
```

`info` shows 127 MB of swap (one small piece of the 128 MB is the header), and `/boot` contains your kernel. Now the big moment. Start it again.

**▶️ Run in the terminal:**

```
qemu-system-x86_64 -m 512M -drive format=raw,if=virtio,file=disk.img
```

**⌨️ Type in Linux by Hand:**

```
cat /root/note.txt
poweroff
```

![The file is still there after a restart](images/04-still-here.png)

*The file is still there after a restart*

**It remembers.** In Part 2, the same file was gone after every start. Now you have a complete operating system: it starts by itself, it has its own programs, and it keeps your files.

Do you want to start again with an empty disk? Delete it with `rm disk.img`, and go back to the beginning of Step 6.

## If something goes wrong

- **`install: cannot read the CD`:** you started without `-cdrom`, or the kernel is the old one. Run `bash build-kernel.sh`, and then `bash build.sh`.
- **`install: command not found`:** you are in the installed system. Only the live system on the CD has the installer.
- **`install: /dev/vda: No such file or directory`:** there is no disk. Check the part with `-drive` in the command.
- **`Failed to get "write" lock`:** the virtual PC is still running in another window. Type `poweroff` there.
- **`Boot failed: not a bootable disk`:** nothing is installed on the disk yet. Do Step 6.
- **`grub rescue>`:** the second stage of GRUB runs, but it does not find its partition. Compare the label in `early.cfg` with the label `LBHBOOT` in `build.sh`.
- **`Unable to mount root fs`:** the kernel did not find the partition `root`. Check `installed.cfg`, and the disk options in `my.config`.
- **`Could not allocate block in ext2 filesystem`:** your Python is bigger than mine. Write `120M` in place of `80M` for `root.img` in `build.sh`.

## Four things to remember

- An installer divides the disk and copies files. The rest is asking questions.
- A partition table says where each partition starts and ends. The GPT is stored twice, for safety.
- The live system gets its files from the `initramfs`. The installed system uses a partition, because of `root=`.
- **Before you switch off, everything must be written to the disk.** That is why `poweroff` exists, and why pulling the plug is a bad idea.

## Your turn: change the plan

Give swap more space, or add a fifth partition called `home`. For that, you need one more line in `main` of the installer, new start sectors, and one more line in `fstab`. A new partition also needs a file system, and that is the interesting part of the puzzle. **Tell me in the comments** how you solved it.

## What comes next in this series

**Keep your `~/my-linux` folder.** Our system is complete, but it does not look like a modern one yet. It starts with white letters on a black screen.

- **Part 6: Add a splash screen.** A ring turns, a bar shows the progress, and a message says what the system is doing. You will draw it yourself, dot by dot, with a small C program. It is the last part, and it is the prettiest one.

Cannot wait? The complete guide and all the code are free on GitHub: https://github.com/rabbicse/mehmet-linux

## 📚 The whole series

- [Part 1: Become Process Number 1](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-1-become-process-number-1-51fb10449de3)
- [Part 2: A Prompt That Listens](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-2-a-prompt-that-listens-4c376f844b3a)
- [Part 3: Apps in Go, Rust and Python](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-3-apps-in-go-rust-and-python-027ca1cf3e35)
- [Part 4: Boot It from a USB Stick](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-4-boot-it-from-a-usb-stick-9ee5c93b2719)
- Part 5: Install It on a Disk (you are here)
- [Part 6: Add a Splash Screen](https://medium.com/@rabbi.cse.sust.bd/linux-by-hand-part-6-add-a-splash-screen-dfe1b6f77200)

## 🙌 Thanks for Reading!

This article is part of the **"Linux by Hand"** series, where we build a small, complete Linux system from scratch: from the first 512 bytes to a system that installs itself on a disk.

If you enjoyed this article, **follow me** to get Part 6, and for more content on software architecture, AI, Machine Learning, Python, Java, .NET, Golang, DevOps and CI/CD, Linux, cloud-native development and event-driven systems.

Your 👏 claps, comments, and shares help keep this knowledge flowing to the community!

## 📌 Let's Connect

💼 [LinkedIn](https://www.linkedin.com/in/mehedicse/)

💻 [GitHub](https://github.com/rabbicse)

📰 Newsletter — Stay updated with fresh content & insights

🎥 [YouTube](https://www.youtube.com/@TechWithMehediHasan) — Tutorials & architecture deep dives

💬 **Have feedback, questions, or topic suggestions?** Drop a comment — I'd love to hear from you.

🚀 **Let's keep building, one small program at a time!**
