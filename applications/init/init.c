/*
 * Mehmet Linux - our very first userspace program.
 *
 * When the kernel finishes booting, it runs ONE program: /init.
 * That program becomes process number 1 (PID 1), the ancestor of every
 * other process. If PID 1 ever exits, the kernel panics. So we never exit.
 *
 * This file is the entire operating system "userspace" for lesson 3.
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/utsname.h>

static void show_file(const char *path, const char *match)
{
    /* Read a kernel-generated file and print lines containing `match`. */
    char line[256];
    FILE *f = fopen(path, "r");
    if (!f) {
        printf("  (could not open %s)\n", path);
        return;
    }
    while (fgets(line, sizeof line, f))
        if (!match || strstr(line, match))
            printf("  %s", line);
    fclose(f);
}

int main(void)
{
    struct utsname u;

    printf("\n");
    printf("==============================================\n");
    printf("   Welcome to Mehmet Linux!                   \n");
    printf("==============================================\n");
    printf("I am /init, process ID %d.\n", getpid());

    /* uname() is a system call: we ask the kernel who it is. */
    uname(&u);
    printf("Kernel: %s %s on %s\n", u.sysname, u.release, u.machine);

    /* Mount the virtual filesystems. Before this, /proc is an empty dir. */
    mkdir("/proc", 0555);
    mkdir("/sys", 0555);
    mkdir("/dev", 0755);
    if (mount("proc", "/proc", "proc", 0, NULL) == 0)
        printf("Mounted /proc (kernel info as files)\n");
    if (mount("sysfs", "/sys", "sysfs", 0, NULL) == 0)
        printf("Mounted /sys  (devices as files)\n");
    if (mount("devtmpfs", "/dev", "devtmpfs", 0, NULL) == 0)
        printf("Mounted /dev  (device files)\n");

    printf("\nCPU, as the kernel sees it:\n");
    show_file("/proc/cpuinfo", "model name");
    printf("Memory:\n");
    show_file("/proc/meminfo", "MemTotal");
    printf("Kernel command line (from GRUB):\n");
    show_file("/proc/cmdline", NULL);

    printf("\nMehmet Linux init finished. Nothing else to run yet.\n");
    printf("PID 1 must never exit, so I will sleep forever.\n");
    fflush(stdout);

    for (;;)
        pause();   /* sleep until a signal arrives, forever */
}
