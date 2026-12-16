/*
 * Mehmet Linux - our very first userspace program.
 *
 * When the kernel finishes booting, it runs ONE program: /init.
 * That program becomes process number 1 (PID 1), the ancestor of every
 * other process. If PID 1 ever exits, the kernel panics. So we never exit.
 *
 * Consoles: GRUB passes "console=tty0 console=ttyS0". The kernel prints
 * its own messages to BOTH, but /dev/console (our stdout) is only the
 * LAST one: the serial port. So we open the screen (tty0) and the serial
 * port (ttyS0) ourselves and write every message to both.
 *
 * This file is the entire operating system "userspace" for lesson 3.
 */
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/utsname.h>

static int outputs[2];
static int n_outputs;

/* printf() to every console we have. */
static void say(const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int len = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (len > (int)sizeof buf - 1)
        len = sizeof buf - 1;
    for (int i = 0; i < n_outputs; i++)
        if (write(outputs[i], buf, len) < 0) { /* nowhere to report */ }
}

static void open_consoles(void)
{
    const char *devs[] = { "/dev/tty0", "/dev/ttyS0" };
    for (int i = 0; i < 2; i++) {
        int fd = open(devs[i], O_WRONLY | O_NOCTTY);
        if (fd >= 0)
            outputs[n_outputs++] = fd;
    }
    if (n_outputs == 0)          /* fallback: whatever /dev/console is */
        outputs[n_outputs++] = STDOUT_FILENO;
}

static void show_file(const char *path, const char *match)
{
    /* Read a kernel-generated file and print lines containing `match`. */
    char line[256];
    FILE *f = fopen(path, "r");
    if (!f) {
        say("  (could not open %s)\n", path);
        return;
    }
    while (fgets(line, sizeof line, f))
        if (!match || strstr(line, match))
            say("  %s", line);
    fclose(f);
}

int main(void)
{
    struct utsname u;
    int ok_proc, ok_sys, ok_dev;

    /* Mount the virtual filesystems. Before this, /proc is an empty dir
     * and /dev has only the console node from our initramfs. */
    mkdir("/proc", 0555);
    mkdir("/sys", 0555);
    mkdir("/dev", 0755);
    ok_proc = mount("proc", "/proc", "proc", 0, NULL) == 0;
    ok_sys  = mount("sysfs", "/sys", "sysfs", 0, NULL) == 0;
    ok_dev  = mount("devtmpfs", "/dev", "devtmpfs", 0, NULL) == 0;

    /* devtmpfs now provides /dev/tty0 and /dev/ttyS0 */
    open_consoles();

    say("\n");
    say("==============================================\n");
    say("   Welcome to Mehmet Linux!                   \n");
    say("==============================================\n");
    say("I am /init, process ID %d.\n", getpid());

    /* uname() is a system call: we ask the kernel who it is. */
    uname(&u);
    say("Kernel: %s %s on %s\n", u.sysname, u.release, u.machine);

    if (ok_proc) say("Mounted /proc (kernel info as files)\n");
    if (ok_sys)  say("Mounted /sys  (devices as files)\n");
    if (ok_dev)  say("Mounted /dev  (device files)\n");
    say("Writing to %d console(s): screen (tty0) + serial (ttyS0)\n",
        n_outputs);

    say("\nCPU, as the kernel sees it:\n");
    show_file("/proc/cpuinfo", "model name");
    say("Memory:\n");
    show_file("/proc/meminfo", "MemTotal");
    say("Kernel command line (from GRUB):\n");
    show_file("/proc/cmdline", NULL);

    say("\nMehmet Linux init finished. Nothing else to run yet.\n");
    say("PID 1 must never exit, so I will sleep forever.\n");

    for (;;)
        pause();   /* sleep until a signal arrives, forever */
}
