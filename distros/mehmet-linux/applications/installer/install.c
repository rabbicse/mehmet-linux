/*
 * Mehmet Linux - /bin/install: install the live system onto a hard disk.
 *
 * You boot the ISO (the "live" system, running from RAM), then type in
 * the mehmet# shell:
 *
 *   install          list the disks Mehmet Linux can be installed on
 *   install vda      ERASE /dev/vda and install Mehmet Linux on it
 *
 * The same steps every OS installer (Ubuntu's included) performs:
 *
 *   1. find the installation medium (our ISO) and mount it at /cdrom
 *   2. write a partition table (MBR) with one partition: sector 2048..end
 *   3. install GRUB: boot.img into the MBR, core.img into sectors 1...
 *   4. ask the kernel to re-read the partition table: /dev/vda1 appears
 *   5. copy the system (a ready-made ext4 filesystem image) to /dev/vda1
 *   6. mount it and grow the filesystem to fill the whole partition
 *
 * After a reboot the BIOS boots the disk: MBR -> GRUB -> kernel, and the
 * kernel mounts /dev/vda1 as the root filesystem "/". Files are now kept.
 */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <linux/fs.h>        /* BLKRRPART */
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/statfs.h>

#define MEDIUM      "/cdrom"                 /* where the ISO is mounted   */
#define TARGET      "/target"                /* where the new disk is mounted */
#define FILES       MEDIUM "/mehmet"         /* installer files in the ISO */
#define PART_START  2048                     /* first sector of partition 1 */
#define SECTOR      512

/* ext4's "grow the filesystem while mounted" request (fs/ext4/ext4.h) */
#define EXT4_IOC_RESIZE_FS _IOW('f', 16, uint64_t)

static char medium_dev[256];                  /* e.g. "vdb" or "sr0" */

static void die(const char *what)
{
    printf("install: ERROR: %s: %s\n", what, strerror(errno));
    exit(1);
}

/* /sys/block/<dev>/<file> holds one number, e.g. size in 512-byte sectors */
static long long sys_number(const char *dev, const char *file)
{
    char path[128], buf[32] = "";
    snprintf(path, sizeof path, "/sys/block/%s/%s", dev, file);
    FILE *f = fopen(path, "r");
    if (!f)
        return -1;
    if (!fgets(buf, sizeof buf, f))
        buf[0] = '\0';
    fclose(f);
    return atoll(buf);
}

/* ---- 1. find and mount the installation medium ------------------- */
static int find_medium(void)
{
    mkdir(MEDIUM, 0755);
    DIR *d = opendir("/sys/block");
    if (!d)
        return -1;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.')
            continue;
        char dev[300];
        snprintf(dev, sizeof dev, "/dev/%s", e->d_name);
        /* the ISO's own filesystem is "iso9660"; other disks fail here */
        if (mount(dev, MEDIUM, "iso9660", MS_RDONLY, NULL) < 0)
            continue;
        if (access(FILES "/rootfs.img", R_OK) == 0) {
            snprintf(medium_dev, sizeof medium_dev, "%s", e->d_name);
            closedir(d);
            return 0;
        }
        umount(MEDIUM);
    }
    closedir(d);
    return -1;
}

/* A disk we may install on: not the medium, not read-only, not a CD,
 * big enough for the system. */
static int usable(const char *dev, long long need_bytes)
{
    if (!strcmp(dev, medium_dev) || !strncmp(dev, "sr", 2) ||
        !strncmp(dev, "loop", 4) || !strncmp(dev, "ram", 3))
        return 0;
    if (sys_number(dev, "ro") != 0)
        return 0;
    return sys_number(dev, "size") * SECTOR >= need_bytes;
}

static long long file_size(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 ? st.st_size : -1;
}

static void list_disks(long long need)
{
    printf("Disks you can install Mehmet Linux on:\n");
    int found = 0;
    DIR *d = opendir("/sys/block");
    struct dirent *e;
    while (d && (e = readdir(d))) {
        if (e->d_name[0] == '.' || !usable(e->d_name, need))
            continue;
        printf("  %-6s %6lld MiB\n", e->d_name,
               sys_number(e->d_name, "size") * SECTOR / (1024 * 1024));
        found++;
    }
    if (d)
        closedir(d);
    if (!found) {
        printf("  (none: add an empty hard disk of at least %lld MiB to the VM)\n",
               need / (1024 * 1024) + 1);
        return;
    }
    printf("To ERASE a disk and install on it, type for example:  install vda\n");
}

/* Copy a whole file into an open file descriptor at an offset */
static void copy_file(const char *path, int out, off_t offset, int progress)
{
    int in = open(path, O_RDONLY);
    if (in < 0)
        die(path);
    long long total = file_size(path), done = 0;
    static char buf[1 << 20];                /* 1 MiB at a time */
    ssize_t n;
    int shown = -1;
    while ((n = read(in, buf, sizeof buf)) > 0) {
        if (pwrite(out, buf, n, offset + done) != n)
            die("write");
        done += n;
        int pct = (int)(done * 100 / total);
        if (progress && pct / 10 != shown) {
            shown = pct / 10;
            printf("      %3d%%  (%lld of %lld MiB)\n", pct,
                   done >> 20, total >> 20);
        }
    }
    close(in);
}

static void le32(unsigned char *p, uint32_t v)   /* little-endian, like x86 */
{
    p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);        /* show each line at once */

    if (find_medium() < 0) {
        printf("install: no installation medium found.\n"
               "Boot from the Mehmet Linux ISO to install.\n");
        return 1;
    }
    long long img = file_size(FILES "/rootfs.img");
    long long need = (long long)PART_START * SECTOR + img;

    if (argc < 2) {
        list_disks(need);
        umount(MEDIUM);
        return 0;
    }
    const char *disk = argv[1];
    if (!strncmp(disk, "/dev/", 5))
        disk += 5;
    if (!usable(disk, need)) {
        printf("install: %s is not a disk you can install on.\n", disk);
        list_disks(need);
        umount(MEDIUM);
        return 1;
    }

    char dev[64], part[64];
    snprintf(dev, sizeof dev, "/dev/%s", disk);
    /* partition 1 of "vda" is "vda1", of "nvme0n1" it is "nvme0n1p1" */
    int digit = disk[strlen(disk) - 1] >= '0' && disk[strlen(disk) - 1] <= '9';
    snprintf(part, sizeof part, "/dev/%s%s1", disk, digit ? "p" : "");

    long long sectors = sys_number(disk, "size");
    printf("Installing Mehmet Linux on %s (%lld MiB). Everything on it is erased.\n",
           dev, sectors * SECTOR / (1024 * 1024));
    printf("[1/6] installation medium: /dev/%s mounted at " MEDIUM "\n", medium_dev);

    int fd = open(dev, O_RDWR);
    if (fd < 0)
        die(dev);

    /* ---- 2. the partition table, inside the MBR (sector 0) ----------- */
    unsigned char mbr[SECTOR] = { 0 };
    int b = open(FILES "/boot.img", O_RDONLY);
    if (b < 0 || read(b, mbr, 440) != 440)  /* GRUB's 440 bytes of boot code */
        die(FILES "/boot.img");
    close(b);
    le32(mbr + 440, (uint32_t)time(NULL) ^ (uint32_t)getpid() << 16); /* disk ID */
    unsigned char *p = mbr + 446;            /* partition entry 1 (16 bytes) */
    p[0] = 0x80;                             /* bootable */
    p[1] = 0xFE; p[2] = 0xFF; p[3] = 0xFF;   /* old CHS start: "use LBA" */
    p[4] = 0x83;                             /* type: Linux */
    p[5] = 0xFE; p[6] = 0xFF; p[7] = 0xFF;   /* old CHS end: "use LBA" */
    long long count = sectors - PART_START;
    if (count > 0xFFFFFFFFLL)                /* MBR limit: 2 TiB */
        count = 0xFFFFFFFFLL;
    le32(p + 8, PART_START);                 /* first sector */
    le32(p + 12, (uint32_t)count);           /* number of sectors */
    mbr[510] = 0x55;                         /* boot signature */
    mbr[511] = 0xAA;
    printf("[2/6] partition table: %s1, sectors %d-%lld, type 83 (Linux)\n",
           dev, PART_START, PART_START + count - 1);

    /* ---- 3. GRUB: core.img in the gap after the MBR, then the MBR ---- */
    if (file_size(FILES "/core.img") > (PART_START - 1) * SECTOR) {
        printf("install: core.img does not fit before the partition\n");
        return 1;
    }
    copy_file(FILES "/core.img", fd, SECTOR, 0);
    if (pwrite(fd, mbr, SECTOR, 0) != SECTOR)
        die("write MBR");
    fsync(fd);
    printf("[3/6] GRUB: boot.img in the MBR, core.img in sectors 1-%lld\n",
           (file_size(FILES "/core.img") + SECTOR - 1) / SECTOR);

    /* ---- 4. the kernel re-reads the partition table ----------------- */
    if (ioctl(fd, BLKRRPART) < 0)
        die("re-read partition table");
    close(fd);
    for (int i = 0; i < 50 && access(part, F_OK) < 0; i++)
        usleep(100 * 1000);                  /* wait for devtmpfs */
    printf("[4/6] kernel re-read the partition table: %s exists\n", part);

    /* ---- 5. copy the system onto the partition ---------------------- */
    printf("[5/6] copying the system (ext4 filesystem image) to %s\n", part);
    int pfd = open(part, O_WRONLY);
    if (pfd < 0)
        die(part);
    copy_file(FILES "/rootfs.img", pfd, 0, 1);
    fsync(pfd);
    close(pfd);

    /* ---- 6. mount it and grow ext4 to the size of the partition ----- */
    mkdir(TARGET, 0755);
    if (mount(part, TARGET, "ext4", 0, NULL) < 0)
        die("mount new partition");
    struct statfs fs;
    statfs(TARGET, &fs);
    uint64_t blocks = (uint64_t)count * SECTOR / fs.f_bsize;
    int dfd = open(TARGET, O_RDONLY | O_DIRECTORY);
    if (dfd < 0 || ioctl(dfd, EXT4_IOC_RESIZE_FS, &blocks) < 0)
        printf("      (could not grow the filesystem: %s)\n", strerror(errno));
    close(dfd);
    statfs(TARGET, &fs);
    printf("[6/6] filesystem grown to %llu MiB\n",
           (unsigned long long)fs.f_blocks * fs.f_bsize / (1024 * 1024));

    umount(TARGET);
    umount(MEDIUM);
    sync();
    printf("\nDone! Mehmet Linux is installed on %s.\n"
           "Type 'poweroff', remove the ISO from the VM, and start it again:\n"
           "it now boots from the disk, and files you create are kept.\n", dev);
    return 0;
}
