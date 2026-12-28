/* The first program of the live system. It is /init in the initramfs.
 *
 * The ISO has one file with the whole system: /live/system.squashfs. It is
 * packed and nobody can change it. We build a normal "/" from it, with
 * three layers (Ubuntu does the same when you try it from a USB stick):
 *
 *      /new   overlay     what you see: both layers as one
 *      /rw    tmpfs       in memory: everything you change goes here
 *      /ro    squashfs    the packed system, only for reading
 *
 * Then /new becomes "/", and the normal /init of Mehmet OS starts. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <linux/loop.h>

#define SYSTEM "/live/system.squashfs"

/* PID 1 must never end. So show the problem and wait. */
static void die(const char *what)
{
    const char *why = strerror(errno);
    const char *tty[] = { "/dev/tty1", "/dev/ttyS0" };

    for (int i = 0; i < 2; i++) {
        int fd = open(tty[i], O_WRONLY | O_NOCTTY);

        dprintf(fd, "\nThe live system cannot start.\n%s: %s\n", what, why);
    }
    for (;;)
        pause();
}

static void must_mount(const char *what, const char *where, const char *type,
                       unsigned long flags, const char *options)
{
    mkdir(where, 0755);
    if (mount(what, where, type, flags, options) < 0)
        die(where);
}

/* Which disk is the ISO? Try all of them: it can be a CD, a USB stick or a
 * virtual disk. We only read, so nothing is changed on your disks. */
static int find_iso(void)
{
    struct dirent **e;
    char dev[300];
    int found = 0, n = scandir("/sys/class/block", &e, NULL, alphasort);

    mkdir("/cdrom", 0755);
    for (int i = 0; i < n; i++) {
        snprintf(dev, sizeof dev, "/dev/%s", e[i]->d_name);
        /* Is there a disk in it? An empty CD drive cannot be opened. */
        int fd = e[i]->d_name[0] == '.' ? -1 : open(dev, O_RDONLY);

        if (fd >= 0)
            close(fd);
        if (!found && fd >= 0 && !mount(dev, "/cdrom", "iso9660", MS_RDONLY, NULL)) {
            found = !access("/cdrom" SYSTEM, R_OK);
            if (!found)
                umount("/cdrom");
        }
        free(e[i]);
    }
    if (n >= 0)
        free(e);
    return found;
}

/* mount() wants a disk, but we have a file. A "loop device" is a disk that
 * is really a file. The kernel removes it when nobody uses it any more. */
static void mount_file(const char *file, const char *where)
{
    int fd = open(file, O_RDONLY), loop = open("/dev/loop0", O_RDONLY);
    struct loop_config c = {
        .fd = fd,
        .info.lo_flags = LO_FLAGS_READ_ONLY | LO_FLAGS_AUTOCLEAR,
    };

    if (fd < 0)
        die(file);
    if (loop < 0 || ioctl(loop, LOOP_CONFIGURE, &c) < 0)
        die("/dev/loop0");
    must_mount("/dev/loop0", where, "squashfs", MS_RDONLY, NULL);
    close(loop);
    close(fd);
}

static void copy_program(const char *from, const char *to)
{
    static char buf[1 << 16];
    int in = open(from, O_RDONLY), out = open(to, O_WRONLY | O_CREAT, 0755);
    ssize_t n;

    if (in < 0 || out < 0)
        die(to);
    while ((n = read(in, buf, sizeof buf)) > 0)
        if (write(out, buf, n) != n)
            die(to);
    fchmod(out, 0755);
    close(in);
    close(out);
}

int main(int argc, char **argv)
{
    mount("dev", "/dev", "devtmpfs", 0, NULL);
    mount("sys", "/sys", "sysfs",    0, NULL);

    /* 1. Find the packed system. Did GRUB already put it in memory (the
     * menu entry "from memory")? Then we don't need the ISO. Else wait up
     * to 10 seconds, because some disks need time to wake up. */
    int in_memory = !access(SYSTEM, R_OK), found = in_memory;

    for (int i = 0; !found && i < 100; i++)
        if (!(found = find_iso()))
            usleep(100000);
    if (!found) {
        errno = ENODEV;
        die("Looking for the ISO");
    }

    /* 2. The three layers */
    mount_file(in_memory ? SYSTEM : "/cdrom" SYSTEM, "/ro");
    must_mount("tmpfs", "/rw", "tmpfs", 0, "mode=0755");
    mkdir("/rw/upper", 0755);
    mkdir("/rw/work", 0755);
    must_mount("overlay", "/new", "overlay", 0,
               "lowerdir=/ro,upperdir=/rw/upper,workdir=/rw/work");

    /* 3. Two things are different in the live system: it has the installer,
     * and it must not use the partitions of the hard disk. The packed
     * system stays as it is. These changes are only in memory. */
    copy_program("/install", "/new/bin/install");
    unlink("/new/etc/fstab");

    /* the installer needs the ISO too */
    if (!in_memory) {
        mkdir("/new/cdrom", 0755);
        if (mount("/cdrom", "/new/cdrom", NULL, MS_MOVE, NULL) < 0)
            die("/new/cdrom");
    }

    /* 4. /new becomes "/". These old files are not needed any more. */
    unlink(SYSTEM);
    unlink("/install");
    unlink("/init");
    umount2("/dev", MNT_DETACH);
    umount2("/sys", MNT_DETACH);
    if (chdir("/new") || mount(".", "/", NULL, MS_MOVE, NULL)
        || chroot(".") || chdir("/"))
        die("changing to the new /");

    execv("/init", argv);           /* now the normal /init is PID 1 */
    die("/init");
}
