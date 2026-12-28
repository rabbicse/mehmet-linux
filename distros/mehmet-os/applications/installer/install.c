/* /bin/install: install Mehmet OS with partitions like Ubuntu's.
 * EVERYTHING ON THAT DISK IS ERASED.
 *
 *   install        shows the disks and asks
 *   install vda    installs on vda, without a question
 *
 *   partition 1  grub    1 MiB    the second part of GRUB (core.img)
 *   partition 2  boot   64 MiB    ext4, /boot: kernel and GRUB's files
 *   partition 3  swap  128 MiB    extra space when the RAM is full
 *   partition 4  root  the rest   ext4, /                             */
#include <dirent.h>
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
#include <sys/statfs.h>
#include <linux/fs.h>

#define MB 2048ULL              /* sectors in 1 MiB (1 sector = 512 bytes) */

/* "grow this mounted ext4 filesystem to N blocks" */
#define EXT4_IOC_RESIZE_FS _IOW('f', 16, uint64_t)

/* ---- the GPT, exactly as it is on the disk ---- */
struct gpt_header {
    char     signature[8];      /* "EFI PART" */
    uint32_t revision, size, crc, zero;
    uint64_t this_sector, other_sector, first_usable, last_usable;
    uint8_t  disk_id[16];
    uint64_t table_sector;
    uint32_t entries, entry_size, table_crc;
} __attribute__((packed));

struct gpt_entry {
    uint8_t  type[16], id[16];
    uint64_t first, last, flags;
    uint16_t name[36];          /* 2 bytes for each letter */
} __attribute__((packed));

static struct gpt_entry table[128];

/* The type tells every operating system what a partition is for. */
#define TYPE_GRUB  "Hah!IdontNeedEFI"   /* really: GRUB's authors chose it */
#define TYPE_LINUX "\xAF\x3D\xC6\x0F\x83\x84\x72\x47\x8E\x79\x3D\x69\xD8\x47\x7D\xE4"
#define TYPE_SWAP  "\x6D\xFD\x57\x06\xAB\xA4\xC4\x43\x84\xE5\x09\x33\xC8\x4B\x4F\x4F"

static void die(const char *what)
{
    printf("install: %s: %s\n", what, strerror(errno));
    exit(1);
}

/* the ISO can be a virtio disk, a SATA/USB disk or a CD drive */
static void mount_iso(void)
{
    const char *name[] = { "vda", "vdb", "sda", "sdb", "sr0", "sr1" };
    char dev[32];

    if (access("/cdrom/install/rootfs.img", R_OK) == 0) {
        printf("1. The ISO is in /cdrom\n");   /* live.c did it already */
        return;
    }
    mkdir("/cdrom", 0755);
    for (int i = 0; i < 6; i++) {
        snprintf(dev, sizeof dev, "/dev/%s", name[i]);
        if (mount(dev, "/cdrom", "iso9660", MS_RDONLY, NULL) < 0)
            continue;
        if (access("/cdrom/install/rootfs.img", R_OK) == 0) {
            printf("1. Found the ISO on %s\n", dev);
            return;
        }
        umount("/cdrom");
    }
    errno = ENOENT;
    die("cannot find the ISO");
}

static void put(int fd, const void *data, size_t size, off_t to)
{
    if (pwrite(fd, data, size, to) != (ssize_t)size)
        die("writing to the disk");
}

/* copy a whole file to a disk or partition, starting at byte "to" */
static void copy(const char *file, int out, off_t to)
{
    static char buf[1 << 20];
    ssize_t n;
    int fd = open(file, O_RDONLY);

    if (fd < 0)
        die(file);
    while ((n = read(fd, buf, sizeof buf)) > 0) {
        put(out, buf, n, to);
        to += n;
    }
    if (n < 0)
        die(file);
    close(fd);
}

/* CRC32: a checksum. A GPT with a wrong checksum is refused. */
static uint32_t crc32(const void *data, size_t size)
{
    const uint8_t *p = data;
    uint32_t crc = 0xFFFFFFFF;

    while (size--) {
        crc ^= *p++;
        for (int i = 0; i < 8; i++)
            crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320 : 0);
    }
    return ~crc;
}

/* every disk and partition has its own random ID (UUID) */
static void random_id(uint8_t *id)
{
    if (getrandom(id, 16, 0) != 16)
        die("random numbers");
}

static void set_part(int n, const char *name, const char *type,
                     uint64_t first, uint64_t last)
{
    struct gpt_entry *e = &table[n - 1];

    memcpy(e->type, type, 16);
    random_id(e->id);
    e->first = first;
    e->last = last;
    for (int i = 0; name[i]; i++)
        e->name[i] = name[i];
    printf("   partition %d: %-4s %5llu MiB\n", n, name,
           (unsigned long long)(last - first + 1) / MB);
}

/* The GPT is written twice: at the start and at the end of the disk. */
static void write_gpt(int disk, uint64_t sectors)
{
    struct gpt_header h = {
        .revision = 0x10000, .size = sizeof h,
        .first_usable = 34, .last_usable = sectors - 34,
        .entries = 128, .entry_size = sizeof table[0],
    };

    memcpy(h.signature, "EFI PART", 8);
    random_id(h.disk_id);
    h.table_crc = crc32(table, sizeof table);
    for (int copy = 0; copy < 2; copy++) {
        h.this_sector  = copy ? sectors - 1 : 1;
        h.other_sector = copy ? 1 : sectors - 1;
        h.table_sector = copy ? sectors - 33 : 2;
        h.crc = 0;
        h.crc = crc32(&h, sizeof h);
        put(disk, table, sizeof table, h.table_sector * 512);
        put(disk, &h, sizeof h, h.this_sector * 512);
    }
}

/* GRUB: boot.img in sector 0, core.img in partition 1 */
static void write_grub(int disk, uint64_t sectors)
{
    uint8_t mbr[512] = { 0 };
    uint64_t core = table[0].first, next = core + 1;
    uint32_t one = 1, count = sectors - 1 > 0xFFFFFFFF ? 0xFFFFFFFF : sectors - 1;
    int fd = open("/cdrom/install/boot.img", O_RDONLY);

    if (fd < 0 || read(fd, mbr, 440) != 440)    /* only the code part */
        die("boot.img");
    close(fd);
    memcpy(mbr + 0x5C, &core, 8);       /* tell boot.img where core.img is */

    /* "Protective MBR": one partition over the whole disk. An old program
     * that does not know GPT then sees a full disk, not an empty one. */
    mbr[450] = 0xEE;
    memcpy(mbr + 454, &one, 4);
    memcpy(mbr + 458, &count, 4);
    mbr[510] = 0x55;
    mbr[511] = 0xAA;
    put(disk, mbr, 512, 0);

    copy("/cdrom/install/core.img", disk, core * 512);
    put(disk, &next, 8, core * 512 + 0x1F4);    /* where core.img goes on */
}

/* open partition N. Its name appears a moment after the table is read. */
static int open_part(const char *dev, int n, char *name, size_t size)
{
    int fd = -1;

    snprintf(name, size, "%s%d", dev, n);
    for (int i = 0; i < 50 && (fd = open(name, O_RDWR)) < 0; i++)
        usleep(100000);
    if (fd < 0)
        die(name);
    return fd;
}

/* What mkswap does: a small header in the first 4096 bytes. */
static void make_swap(int fd, uint64_t sectors)
{
    uint8_t page[4096] = { 0 };
    uint32_t version = 1, last_page = sectors / 8 - 1;

    memcpy(page + 1024, &version, 4);
    memcpy(page + 1028, &last_page, 4);
    random_id(page + 1036);
    memcpy(page + 4086, "SWAPSPACE2", 10);
    put(fd, page, sizeof page, 0);
}

/* rootfs.img is only 64 MiB: grow it until the partition is full */
static void grow_root(const char *part, uint64_t sectors)
{
    uint64_t blocks = sectors / 8;      /* 1 block = 4096 bytes */
    struct statfs f;
    int fd;

    mkdir("/target", 0755);
    if (mount(part, "/target", "ext4", 0, NULL) < 0)
        die("mounting the new /");
    fd = open("/target", O_RDONLY);
    if (fd < 0 || ioctl(fd, EXT4_IOC_RESIZE_FS, &blocks) < 0)
        die("growing /");
    close(fd);
    statfs("/target", &f);
    printf("   / has %llu MiB now\n",
           (unsigned long long)f.f_blocks * f.f_bsize >> 20);
    if (umount("/target") < 0)
        die("unmounting the new /");
}

/* read one line from the keyboard, without the Enter at the end */
static void answer(const char *question, char *text, int size)
{
    printf("%s", question);
    if (!fgets(text, size, stdin))
        *text = 0;
    text[strcspn(text, "\r\n")] = 0;
}

/* Is this a disk that we can install on? Gives its size in MiB, or 0. */
static unsigned long long usable(const char *name)
{
    uint64_t size = 0;
    char dev[300];
    int fd;

    if (!strncmp(name, "loop", 4) || !strncmp(name, "sr", 2))
        return 0;                       /* a file, or a CD drive */
    snprintf(dev, sizeof dev, "/sys/class/block/%s/partition", name);
    if (access(dev, F_OK) == 0)
        return 0;                       /* only a part of a disk */
    snprintf(dev, sizeof dev, "/dev/%s", name);
    fd = open(dev, O_RDONLY | O_EXCL);  /* the ISO is in use: that fails */
    if (fd < 0)
        return 0;
    if (ioctl(fd, BLKGETSIZE64, &size) < 0)
        size = 0;
    close(fd);
    return size >> 20;
}

/* Show the disks and ask. Gives 1 if the user is sure. */
static int ask(char *name, int size)
{
    struct dirent **e, *p;
    char path[300], sure[8];
    int count = 0, n = scandir("/sys/class/block", &e, NULL, alphasort);

    /* \033[1;36m = write in cyan, \033[1;31m = in red, \033[0m = normal */
    printf("\033[1;36mInstall Mehmet OS on a hard disk\033[0m\n\n"
           "\033[1;36mDISK      SIZE       PARTITIONS\033[0m\n");
    for (int i = 0; i < n; i++) {
        unsigned long long mb = usable(e[i]->d_name);
        int parts = 0;

        if (mb) {
            /* the partitions of vda are folders: vda/vda1, vda/vda2 ... */
            snprintf(path, sizeof path, "/sys/class/block/%s", e[i]->d_name);
            DIR *d = opendir(path);
            while (d && (p = readdir(d)))
                parts += !strncmp(p->d_name, e[i]->d_name, strlen(e[i]->d_name));
            if (d) closedir(d);
            printf("%-8s %5llu MiB  %d\n", e[i]->d_name, mb, parts);
            count++;
        }
        free(e[i]);
    }
    if (n >= 0) free(e);
    if (!count) {
        printf("There is no hard disk.\n");
        return 0;
    }

    answer("\nWhich disk? Type its name, or only Enter to stop: ", name, size);
    if (!*name)
        return 0;
    if (strchr(name, '/') || !usable(name)) {
        printf("%s is not in the list.\n", name);
        return 0;
    }
    printf("\n\033[1;31mEVERYTHING on %s will be erased.\033[0m ", name);
    answer("Are you sure? Type yes: ", sure, sizeof sure);
    printf("\n");
    return !strcmp(sure, "yes");
}

int main(int argc, char **argv)
{
    uint64_t size, sectors, last;
    char name[16], dev[32], part[40];
    int disk, fd;

    setvbuf(stdout, NULL, _IONBF, 0);
    if (getuid() != 0) {
        printf("install: only root can do this. Type: su\n");
        return 1;
    }
    if (argc > 1) {
        snprintf(name, sizeof name, "%s", argv[1]);
    } else if (!ask(name, sizeof name)) {
        printf("Nothing was changed. To try again: su, then install\n");
        return 1;
    }
    mount_iso();

    /* O_EXCL: refuse a disk that is in use, for example the ISO itself */
    snprintf(dev, sizeof dev, "/dev/%s", name);
    disk = open(dev, O_RDWR | O_EXCL);
    if (disk < 0 || ioctl(disk, BLKGETSIZE64, &size) < 0)
        die(dev);
    sectors = size / 512;
    if (sectors < 300 * MB) {
        printf("install: %s is too small. It needs 300 MiB.\n", dev);
        return 1;
    }

    printf("2. Writing the partition table (GPT)\n");
    last = (sectors - 34) / MB * MB - 1;        /* end on a whole MiB */
    set_part(1, "grub", TYPE_GRUB,    1 * MB,   2 * MB - 1);
    set_part(2, "boot", TYPE_LINUX,   2 * MB,  66 * MB - 1);
    set_part(3, "swap", TYPE_SWAP,   66 * MB, 194 * MB - 1);
    set_part(4, "root", TYPE_LINUX, 194 * MB, last);
    write_gpt(disk, sectors);

    printf("3. Writing GRUB\n");
    write_grub(disk, sectors);
    if (fsync(disk) < 0 || ioctl(disk, BLKRRPART) < 0)  /* read the new table */
        die("reading the new partition table");
    close(disk);

    printf("4. Copying /boot\n");
    fd = open_part(dev, 2, part, sizeof part);
    copy("/cdrom/install/bootfs.img", fd, 0);
    if (fsync(fd) < 0) die(part);
    close(fd);

    printf("5. Making swap\n");
    fd = open_part(dev, 3, part, sizeof part);
    make_swap(fd, 128 * MB);
    if (fsync(fd) < 0) die(part);
    close(fd);

    printf("6. Copying /\n");
    fd = open_part(dev, 4, part, sizeof part);
    copy("/cdrom/install/rootfs.img", fd, 0);
    if (fsync(fd) < 0) die(part);
    close(fd);
    grow_root(part, last + 1 - 194 * MB);

    sync();
    printf("Done! Mehmet OS is installed on %s.\n"
           "Type poweroff, take the ISO out, and start the PC again.\n", dev);
    return 0;
}
