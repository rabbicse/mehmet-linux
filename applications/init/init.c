/*
 * Mehmet Linux - /init, the first userspace program (PID 1).
 *
 * When the kernel finishes booting, it runs ONE program: /init.
 * That program becomes process number 1, the ancestor of every other
 * process. If PID 1 ever exits, the kernel panics. So we never exit.
 *
 * What this init does:
 *   1. mounts /proc, /sys, /dev          (kernel information as files)
 *   2. opens the screen and serial consoles
 *   3. starts /bin/hello as a NEW process (fork + execve)
 *   4. runs a tiny shell: help, hello, info, reboot, poweroff
 *   5. reacts to Ctrl+Alt+Del and to the ACPI power button
 *
 * Shutdown and reboot are NOT automatic in Linux: a program must ask the
 * kernel with the reboot() system call. On a normal distribution systemd
 * does this; here it is us.
 */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/wait.h>

/* ------------------------------------------------------------------ */
/* Consoles                                                            */
/*                                                                     */
/* GRUB passes "console=tty0 console=ttyS0". The kernel prints its own */
/* messages to BOTH, but /dev/console (our stdout) is only the LAST    */
/* one: the serial port. So we open the screen (tty0) and the serial   */
/* port (ttyS0) ourselves, write to both and read commands from both.  */
/* ------------------------------------------------------------------ */
static int consoles[2];
static int n_consoles;

static void say(const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    int len = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (len > (int)sizeof buf - 1)
        len = sizeof buf - 1;
    for (int i = 0; i < n_consoles; i++)
        if (write(consoles[i], buf, len) < 0) { /* nowhere to report */ }
}

static void open_consoles(void)
{
    const char *devs[] = { "/dev/tty0", "/dev/ttyS0" };
    for (int i = 0; i < 2; i++) {
        int fd = open(devs[i], O_RDWR | O_NOCTTY);
        if (fd >= 0)
            consoles[n_consoles++] = fd;
    }
    if (n_consoles == 0)          /* fallback: whatever /dev/console is */
        consoles[n_consoles++] = STDOUT_FILENO;
}

/* ------------------------------------------------------------------ */
/* Running another program: fork() + execve()                          */
/* ------------------------------------------------------------------ */
static void run_program(const char *path)
{
    int pipefd[2];
    if (pipe(pipefd) < 0) {
        say("pipe failed: %s\n", strerror(errno));
        return;
    }

    pid_t pid = fork();           /* now there are TWO copies of us */
    if (pid < 0) {
        say("fork failed: %s\n", strerror(errno));
        return;
    }
    if (pid == 0) {
        /* CHILD: send our output into the pipe, then become `path`. */
        dup2(pipefd[1], STDOUT_FILENO);
        dup2(pipefd[1], STDERR_FILENO);
        close(pipefd[0]);
        close(pipefd[1]);
        char *argv[] = { (char *)path, NULL };
        char *envp[] = { "PATH=/bin", NULL };
        execve(path, argv, envp); /* only returns on error */
        _exit(127);
    }

    /* PARENT (still /init): copy the child's output to every console. */
    close(pipefd[1]);
    char buf[512];
    ssize_t n;
    while ((n = read(pipefd[0], buf, sizeof buf)) > 0)
        for (int i = 0; i < n_consoles; i++)
            if (write(consoles[i], buf, n) < 0) { }
    close(pipefd[0]);

    int status;
    waitpid(pid, &status, 0);     /* collect the child's exit status */
    if (WIFEXITED(status))
        say("[init] %s (PID %d) exited with status %d\n",
            path, pid, WEXITSTATUS(status));
}

/* ------------------------------------------------------------------ */
/* System information from the kernel's virtual files                  */
/* ------------------------------------------------------------------ */
static void show_file(const char *path, const char *match)
{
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

static void show_info(void)
{
    struct utsname u;
    uname(&u);                    /* a system call: "kernel, who are you?" */
    say("Kernel: %s %s on %s\n", u.sysname, u.release, u.machine);
    say("CPU:\n");
    show_file("/proc/cpuinfo", "model name");
    say("Memory:\n");
    show_file("/proc/meminfo", "MemTotal");
    say("Kernel command line (from GRUB):\n");
    show_file("/proc/cmdline", NULL);
}

/* ------------------------------------------------------------------ */
/* Power: the reboot() system call                                     */
/* ------------------------------------------------------------------ */
static void power(int how)
{
    say("[init] %s...\n", how == RB_POWER_OFF ? "Powering off" : "Rebooting");
    sync();                       /* flush any cached disk writes */
    reboot(how);                  /* if this returns, it failed */
    say("[init] reboot(%s) failed: %s. Halting the CPU instead.\n",
        how == RB_POWER_OFF ? "POWER_OFF" : "AUTOBOOT", strerror(errno));
    reboot(RB_HALT_SYSTEM);
}

/* Ctrl+Alt+Del: after reboot(RB_DISABLE_CAD) the kernel no longer resets
 * the machine instantly; it sends SIGINT to PID 1 and lets us decide. */
static volatile sig_atomic_t ctrl_alt_del;
static void on_sigint(int sig) { (void)sig; ctrl_alt_del = 1; }

/* The ACPI power button appears as an input device: /dev/input/eventN */
static int open_power_button(void)
{
    char path[64], name[128];
    for (int i = 0; i < 16; i++) {
        snprintf(path, sizeof path, "/dev/input/event%d", i);
        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd < 0)
            continue;
        if (ioctl(fd, EVIOCGNAME(sizeof name), name) >= 0 &&
            strstr(name, "Power Button")) {
            say("[init] power button: %s (%s)\n", path, name);
            return fd;
        }
        close(fd);
    }
    return -1;
}

/* ------------------------------------------------------------------ */
/* The shell                                                           */
/* ------------------------------------------------------------------ */
static void help(void)
{
    say("Commands:\n"
        "  hello     run /bin/hello as a new process\n"
        "  info      kernel, CPU and memory information\n"
        "  reboot    restart the machine\n"
        "  poweroff  switch the machine off (needs ACPI)\n"
        "  help      this list\n"
        "Also: Ctrl+Alt+Del reboots, the VM's power button powers off.\n");
}

static void run_command(char *line)
{
    /* trim spaces and the newline */
    char *end = line + strlen(line);
    while (end > line && (end[-1] == '\n' || end[-1] == '\r' || end[-1] == ' '))
        *--end = '\0';
    while (*line == ' ')
        line++;

    if (*line == '\0')                     return;
    else if (!strcmp(line, "help"))        help();
    else if (!strcmp(line, "hello"))       run_program("/bin/hello");
    else if (!strcmp(line, "info"))        show_info();
    else if (!strcmp(line, "reboot"))      power(RB_AUTOBOOT);
    else if (!strcmp(line, "poweroff"))    power(RB_POWER_OFF);
    else say("unknown command: %s (type help)\n", line);
}

int main(void)
{
    /* 1. virtual filesystems */
    mkdir("/proc", 0555);
    mkdir("/sys", 0555);
    mkdir("/dev", 0755);
    mount("proc", "/proc", "proc", 0, NULL);
    mount("sysfs", "/sys", "sysfs", 0, NULL);
    mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);

    /* 2. consoles (devtmpfs now provides /dev/tty0 and /dev/ttyS0) */
    open_consoles();

    say("\n");
    say("==============================================\n");
    say("   Welcome to Mehmet Linux!                   \n");
    say("==============================================\n");
    say("I am /init, process ID %d.\n", getpid());
    show_info();

    /* 3. our first separate program */
    say("\n[init] starting /bin/hello ...\n");
    run_program("/bin/hello");

    /* 5. Ctrl+Alt+Del and the power button */
    struct sigaction sa = { 0 };
    sa.sa_handler = on_sigint;    /* no SA_RESTART: poll() wakes up */
    sigaction(SIGINT, &sa, NULL);
    reboot(RB_DISABLE_CAD);
    int button = open_power_button();

    /* 4. the shell loop: wait for input on any console or the button */
    say("\n");
    help();
    say("\nmehmet# ");

    for (;;) {
        struct pollfd fds[3];
        int n = 0;
        for (int i = 0; i < n_consoles; i++)
            fds[n++] = (struct pollfd){ .fd = consoles[i], .events = POLLIN };
        if (button >= 0)
            fds[n++] = (struct pollfd){ .fd = button, .events = POLLIN };

        int r = poll(fds, n, -1);
        if (ctrl_alt_del) {
            say("\n[init] Ctrl+Alt+Del pressed\n");
            power(RB_AUTOBOOT);
        }
        if (r <= 0)
            continue;

        for (int i = 0; i < n; i++) {
            if (!(fds[i].revents & POLLIN))
                continue;
            if (fds[i].fd == button) {
                struct input_event ev;
                while (read(button, &ev, sizeof ev) == sizeof ev)
                    if (ev.type == EV_KEY && ev.code == KEY_POWER && ev.value == 1) {
                        say("\n[init] power button pressed\n");
                        power(RB_POWER_OFF);
                    }
                continue;
            }
            /* consoles are in "canonical" mode: one read() = one line */
            char line[256];
            ssize_t len = read(fds[i].fd, line, sizeof line - 1);
            if (len <= 0)
                continue;
            line[len] = '\0';
            run_command(line);
            say("mehmet# ");
        }
    }
}
