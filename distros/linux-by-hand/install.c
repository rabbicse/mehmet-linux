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
