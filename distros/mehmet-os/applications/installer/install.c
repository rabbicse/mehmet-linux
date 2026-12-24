/* /bin/install: copy Mehmet Linux from the ISO to a hard disk.
 * EVERYTHING ON THAT DISK IS ERASED. Usage: install vda */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <linux/fs.h>

#define START 2048              /* first sector of the partition = 1 MiB */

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

/* copy a whole file to the disk, starting at byte "to" */
static void copy(const char *file, int disk, off_t to)
{
    static char buf[1 << 20];
    ssize_t n;
    int fd = open(file, O_RDONLY);

    if (fd < 0)
        die(file);
    while ((n = read(fd, buf, sizeof buf)) > 0) {
        if (pwrite(disk, buf, n, to) != n)
            die("writing to the disk");
        to += n;
    }
    if (n < 0)
        die(file);
    close(fd);
}

int main(int argc, char **argv)
{
    unsigned char mbr[512] = { 0 };
    uint32_t start = START, count, disk_id = 0x12345678;
    uint64_t disk_size;
    struct stat st;
    char dev[32];
    int disk, fd;

    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 2) {
        printf("Usage: install DISK     example: install vda\n"
               "Everything on that disk is erased!\n");
        return 1;
    }
    mount_iso();

    /* O_EXCL: refuse a disk that is in use, for example the ISO itself */
    snprintf(dev, sizeof dev, "/dev/%s", argv[1]);
    disk = open(dev, O_RDWR | O_EXCL);
    if (disk < 0)
        die(dev);
    if (stat("/cdrom/install/rootfs.img", &st) < 0)
        die("rootfs.img");
    if (ioctl(disk, BLKGETSIZE64, &disk_size) < 0)
        die(dev);
    if (disk_size < START * 512ULL + st.st_size) {
        errno = ENOSPC;
        die(dev);
    }

    printf("2. Copying the system to partition 1\n");
    copy("/cdrom/install/rootfs.img", disk, START * 512LL);

    printf("3. Writing GRUB\n");
    copy("/cdrom/install/core.img", disk, 512);

    printf("4. Writing the MBR and the partition table\n");
    fd = open("/cdrom/install/boot.img", O_RDONLY);
    if (fd < 0 || read(fd, mbr, 440) != 440)    /* only the code part */
        die("boot.img");
    count = st.st_size / 512;
    memcpy(mbr + 440, &disk_id, 4);
    mbr[446] = 0x80;                            /* bootable */
    memset(mbr + 447, 0xFF, 3);                 /* old CHS address: unused */
    mbr[450] = 0x83;                            /* type: Linux */
    memset(mbr + 451, 0xFF, 3);
    memcpy(mbr + 454, &start, 4);               /* first sector */
    memcpy(mbr + 458, &count, 4);               /* number of sectors */
    mbr[510] = 0x55;
    mbr[511] = 0xAA;
    if (pwrite(disk, mbr, 512, 0) != 512 || fsync(disk) < 0)
        die("writing the MBR");

    close(fd);
    umount("/cdrom");
    printf("Done! Mehmet Linux is installed on %s.\n", dev);
    return 0;
}