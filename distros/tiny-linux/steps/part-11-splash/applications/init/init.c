/* /init: the first program (PID 1). Mounts /dev /proc /sys and
 * the partitions in /etc/fstab, then runs one shell on the screen and
 * one on the serial port. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/swap.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include <sys/vfs.h>
#include <sys/wait.h>

/* Find a partition by its name in the GPT: "boot" -> "/dev/vda2".
 * The kernel lists every partition in /sys/class/block. */
static int find_part(const char *label, char *dev, size_t size)
{
    char path[300], line[128], want[64];
    struct dirent *e;
    int found = 0;
    DIR *d = opendir("/sys/class/block");

    snprintf(want, sizeof want, "PARTNAME=%s\n", label);
    while (d && !found && (e = readdir(d))) {
        snprintf(path, sizeof path, "/sys/class/block/%s/uevent", e->d_name);
        FILE *f = fopen(path, "r");
        while (f && fgets(line, sizeof line, f))
            if (!strcmp(line, want))
                found = 1;
        if (f) fclose(f);
        if (found)
            snprintf(dev, size, "/dev/%s", e->d_name);
    }
    if (d) closedir(d);
    return found;
}

/* Read /etc/fstab. start=1: mount everything. start=0: unmount it again.
 * The live system has no /etc/fstab, so nothing happens there. */
static void fstab(int start)
{
    char line[256], what[64], where[64], type[16], dev[300];
    FILE *f = fopen("/etc/fstab", "r");
    int bad;

    while (f && fgets(line, sizeof line, f)) {
        if (line[0] == '#' || sscanf(line, "%63s %63s %15s", what, where, type) != 3)
            continue;
        if (!strcmp(where, "/"))            /* the kernel did this one */
            continue;
        if (strncmp(what, "PARTLABEL=", 10) || !find_part(what + 10, dev, sizeof dev)) {
            printf("fstab: cannot find %s\n", what);
            continue;
        }
        if (!strcmp(type, "swap"))
            bad = start ? swapon(dev, 0) : swapoff(dev);
        else
            bad = start ? mount(dev, where, type, 0, NULL) : umount(where);
        if (bad)
            printf("fstab: %s: %s\n", what, strerror(errno));
    }
    if (f) fclose(f);
}

/* list the disks and partitions, like lsblk on Ubuntu */
static void disks(void)
{
    char path[300], line[128];
    struct dirent **e;
    int n = scandir("/sys/class/block", &e, NULL, alphasort);

    printf("NAME      SIZE       LABEL\n");
    for (int i = 0; i < n; i++) {
        unsigned long long sectors = 0;
        char label[64] = "";
        FILE *f;

        snprintf(path, sizeof path, "/sys/class/block/%s/size", e[i]->d_name);
        if ((f = fopen(path, "r"))) {
            if (fscanf(f, "%llu", &sectors) != 1) sectors = 0;
            fclose(f);
        }
        snprintf(path, sizeof path, "/sys/class/block/%s/uevent", e[i]->d_name);
        if ((f = fopen(path, "r"))) {
            while (fgets(line, sizeof line, f))
                sscanf(line, "PARTNAME=%63s", label);
            fclose(f);
        }
        if (sectors && strncmp(e[i]->d_name, "sr", 2))      /* not the CD drive */
            printf("%-8s %5llu MiB  %s\n", e[i]->d_name, sectors / 2048, label);
        free(e[i]);
    }
    if (n >= 0) free(e);
}

static void info(void)
{
    struct utsname u;
    struct sysinfo s;
    struct statfs f;

    uname(&u);
    sysinfo(&s);
    statfs("/", &f);
    printf("System : Mehmet Linux (%s)\n", u.machine);
    printf("Kernel : %s %s\n", u.sysname, u.release);
    printf("Memory : %lu MiB\n", s.totalram * s.mem_unit >> 20);
    printf("Swap   : %lu MiB\n", s.totalswap * s.mem_unit >> 20);
    /* 0xEF53 is the "magic number" of ext4 */
    printf("Root   : %s\n", f.f_type == 0xEF53
           ? "hard disk (ext4), files are kept"
           : "RAM (live system), files are lost at power off");
}

static void ls(const char *path)
{
    struct dirent *e;
    DIR *d = opendir(path);

    if (!d) { printf("ls: %s: %s\n", path, strerror(errno)); return; }
    while ((e = readdir(d)))
        if (e->d_name[0] != '.')
            printf("%s  ", e->d_name);
    printf("\n");
    closedir(d);
}

static void cat(const char *path)
{
    int c;
    FILE *f = fopen(path, "r");

    if (!f) { printf("cat: %s: %s\n", path, strerror(errno)); return; }
    while ((c = fgetc(f)) != EOF)
        putchar(c);
    fclose(f);
}

/* write FILE some words */
static void write_file(char **arg, int n)
{
    FILE *f = fopen(arg[1], "w");

    if (!f) { printf("write: %s: %s\n", arg[1], strerror(errno)); return; }
    for (int i = 2; i < n; i++)
        fprintf(f, "%s%s", arg[i], i < n - 1 ? " " : "\n");
    fclose(f);
    sync();                     /* put it on the disk now, not later */
}

/* Start /bin/splash and go on at once. It returns the number of the new
 * process, so the caller can wait for it later. */
static pid_t splash(const char *what)
{
    pid_t pid = fork();

    if (pid == 0) {
        execl("/bin/splash", "splash", what, NULL);
        _exit(1);
    }
    return pid;
}

static void power(int how)
{
    pid_t pid = splash("off");  /* the picture is there while we work */

    fstab(0);                   /* swap off, unmount /boot */
    waitpid(pid, NULL, 0);
    sync();                     /* save everything, then lock "/" */
    mount(NULL, "/", NULL, MS_REMOUNT | MS_RDONLY, NULL);
    reboot(how);
}

/* run /bin/NAME as a new process and wait until it ends */
static void run(char **arg)
{
    char path[128];
    pid_t pid;

    snprintf(path, sizeof path, "/bin/%s", arg[0]);
    pid = fork();
    if (pid == 0) {             /* the copy becomes the new program */
        execv(path, arg);
        printf("%s: command not found. Type: help\n", arg[0]);
        fflush(stdout);
        _exit(127);
    }
    waitpid(pid, NULL, 0);
}

static void shell(const char *tty)
{
    char line[256], *arg[32];
    int n, fd;

    setsid();
    fd = open(tty, O_RDWR);
    if (fd < 0)
        _exit(1);
    ioctl(fd, TIOCSCTTY, 0);    /* this terminal belongs to us */
    dup2(fd, 0);                /* 0 = input, 1 = output, 2 = errors */
    dup2(fd, 1);
    dup2(fd, 2);

    printf("\nWelcome to Mehmet Linux! Type: help\n\n");
    info();
    for (;;) {
        printf("\nmehmet# ");
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin))
            _exit(0);

        /* cut the line into words */
        n = 0;
        for (char *w = strtok(line, " \t\r\n"); w && n < 31; w = strtok(NULL, " \t\r\n"))
            arg[n++] = w;
        arg[n] = NULL;
        if (n == 0)
            continue;

        if      (!strcmp(arg[0], "help"))
            printf("info  disks  ls [DIR]  cat FILE  write FILE TEXT  reboot  poweroff\n"
                   "Programs in /bin work too. Look with: ls /bin\n");
        else if (!strcmp(arg[0], "info"))             info();
        else if (!strcmp(arg[0], "disks"))            disks();
        else if (!strcmp(arg[0], "ls"))               ls(n > 1 ? arg[1] : "/");
        else if (!strcmp(arg[0], "cat") && n > 1)     cat(arg[1]);
        else if (!strcmp(arg[0], "write") && n > 2)   write_file(arg, n);
        else if (!strcmp(arg[0], "reboot"))           power(RB_AUTOBOOT);
        else if (!strcmp(arg[0], "poweroff"))         power(RB_POWER_OFF);
        else                                          run(arg);
        fflush(stdout);
    }
}

int main(void)
{
    const char *tty[] = { "/dev/tty1", "/dev/ttyS0" };  /* screen, serial */

    mount("dev",  "/dev",  "devtmpfs", 0, NULL);
    mount("proc", "/proc", "proc",     0, NULL);
    mount("sys",  "/sys",  "sysfs",    0, NULL);

    /* the picture and the real work, both at the same time */
    pid_t pid = splash("boot");
    fstab(1);
    waitpid(pid, NULL, 0);

    for (int i = 0; i < 2; i++)
        if (fork() == 0)
            shell(tty[i]);

    /* PID 1 must never end. It also cleans up processes that ended. */
    for (;;)
        if (wait(NULL) < 0)
            pause();
}
