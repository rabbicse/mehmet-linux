/*
 * Mehmet Linux - /init, the first userspace program (PID 1).
 *
 * When the kernel finishes booting, it runs ONE program: /init.
 * That program becomes process number 1, the ancestor of every other
 * process. If PID 1 ever exits, the kernel panics. So we never exit.
 *
 * What this init does:
 *   1. mounts /proc, /sys, /dev          (kernel information as files)
 *   2. opens the screen and serial consoles, sets the hostname
 *   3. shows full system information     (like `neofetch`)
 *   4. starts /bin/hello as a NEW process (fork + execve)
 *   5. runs a tiny shell: help, info, hello, dmesg, clear, reboot, poweroff
 *   6. reacts to Ctrl+Alt+Del and to the ACPI power button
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
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/klog.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>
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

/* ANSI escape codes: the screen driver (and serial terminals) understand
 * these byte sequences as commands instead of text. */
#define CLEAR   "\033[2J\033[H"   /* erase screen, cursor to top-left */
#define BOLD    "\033[1m"
#define CYAN    "\033[36m"
#define YELLOW  "\033[33m"
#define GREEN   "\033[32m"
#define RESET   "\033[0m"

/* ------------------------------------------------------------------ */
/* Small file helpers                                                  */
/* ------------------------------------------------------------------ */

/* Read a whole small file into buf. Returns 0 on success. */
static int read_file(const char *path, char *buf, size_t size)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0)
        return -1;
    ssize_t n = read(fd, buf, size - 1);
    close(fd);
    if (n < 0)
        return -1;
    buf[n] = '\0';
    while (n > 0 && buf[n - 1] == '\n')
        buf[--n] = '\0';
    return 0;
}

/* Find "KEY=value" (value optionally in quotes) in a file like
 * /etc/os-release and copy value into out. */
static void read_key(const char *path, const char *key, char *out, size_t size)
{
    char line[256];
    size_t klen = strlen(key);
    snprintf(out, size, "?");
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, key, klen) || line[klen] != '=')
            continue;
        char *v = line + klen + 1;
        v[strcspn(v, "\n")] = '\0';
        if (*v == '"') {
            v++;
            v[strcspn(v, "\"")] = '\0';
        }
        size_t len = strlen(v);
        if (len >= size)
            len = size - 1;
        memcpy(out, v, len);
        out[len] = '\0';
        break;
    }
    fclose(f);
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
/* System information: everything comes from the kernel                */
/* ------------------------------------------------------------------ */
/* The big "MEHMET LINUX" banner.
 *
 * A tiny pixel font: every letter is 5 rows of text where '#' means
 * "pixel on". We print each pixel as the block character U+2588 (█).
 * The kernel turns that UTF-8 character into the matching glyph of the
 * VGA font (needs CONFIG_CONSOLE_TRANSLATIONS, which we have).
 * Exercise: add more letters and print your own name. */
#define FONT_ROWS 5
static const struct { char ch; const char *row[FONT_ROWS]; } font[] = {
    { 'M', { "#   #", "## ##", "# # #", "#   #", "#   #" } },
    { 'E', { "#####", "#    ", "#### ", "#    ", "#####" } },
    { 'H', { "#   #", "#   #", "#####", "#   #", "#   #" } },
    { 'T', { "#####", "  #  ", "  #  ", "  #  ", "  #  " } },
    { 'L', { "#    ", "#    ", "#    ", "#    ", "#####" } },
    { 'I', { "###",   " # ",   " # ",   " # ",   "###"   } },
    { 'N', { "#   #", "##  #", "# # #", "#  ##", "#   #" } },
    { 'U', { "#   #", "#   #", "#   #", "#   #", " ### " } },
    { 'X', { "#   #", " # # ", "  #  ", " # # ", "#   #" } },
};

static const char *const *glyph(char ch)
{
    for (size_t i = 0; i < sizeof font / sizeof font[0]; i++)
        if (font[i].ch == ch)
            return font[i].row;
    return NULL;                  /* unknown letter: skipped */
}

static void banner(void)
{
    static const char *words[]  = { "MEHMET",    "LINUX"     };
    static const char *colors[] = { BOLD CYAN,   BOLD YELLOW };

    for (int r = 0; r < FONT_ROWS; r++) {
        char line[1024];
        size_t n = 0;
        for (int w = 0; w < 2; w++) {
            n += snprintf(line + n, sizeof line - n, "%s", colors[w]);
            for (const char *c = words[w]; *c; c++) {
                const char *const *g = glyph(*c);
                if (!g)
                    continue;
                for (const char *p = g[r]; *p; p++)
                    n += snprintf(line + n, sizeof line - n, "%s",
                                  *p == '#' ? "█" : " ");
                n += snprintf(line + n, sizeof line - n, " ");  /* gap */
            }
            n += snprintf(line + n, sizeof line - n, "   "); /* word gap */
        }
        say("%s" RESET "\n", line);
    }
}

/* System information, laid out for the 80x25 VGA screen:
 * long values get a whole row, short ones share a row in two columns. */
#define INFO_LINES 12
static char info[INFO_LINES][192];
static int n_info;

static void add_info(const char *label, const char *fmt, ...)
{
    char value[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(value, sizeof value, fmt, ap);
    va_end(ap);
    if (n_info < INFO_LINES)    /* 9 + 1 + 69 = 79 columns */
        snprintf(info[n_info++], sizeof info[0],
                 YELLOW "%-9s" RESET " %.69s", label, value);
}

static void add_info2(const char *l1, const char *v1,
                      const char *l2, const char *v2)
{
    if (n_info < INFO_LINES)    /* two columns of 40 */
        snprintf(info[n_info++], sizeof info[0],
                 YELLOW "%-9s" RESET " %-29.29s "
                 YELLOW "%-9s" RESET " %.29s", l1, v1, l2, v2);
}

static void show_info(void)
{
    struct utsname u;
    struct sysinfo si;
    char os[96], host[65], ver[512], cmdline[256];
    char cpu[96] = "?", compiler[96] = "?", mounts[128] = "";

    uname(&u);                    /* system call: kernel name + version */
    sysinfo(&si);                 /* system call: uptime, RAM, processes */
    read_key("/etc/os-release", "PRETTY_NAME", os, sizeof os);
    gethostname(host, sizeof host);
    if (read_file("/proc/cmdline", cmdline, sizeof cmdline) < 0)
        snprintf(cmdline, sizeof cmdline, "?");

    /* /proc/version: "Linux version 7.3.9-mehmet (mehmet@mehmet-linux)
     *                 (gcc (Ubuntu ...) 15.x, GNU ld ...) #3 ..." */
    if (read_file("/proc/version", ver, sizeof ver) == 0) {
        char *g = strstr(ver, "(gcc");
        if (g) {
            snprintf(compiler, sizeof compiler, "%s", g + 1);
            compiler[strcspn(compiler, ",")] = '\0';
        }
    }

    /* first "model name" line of /proc/cpuinfo */
    FILE *f = fopen("/proc/cpuinfo", "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof line, f))
            if (!strncmp(line, "model name", 10)) {
                char *v = strchr(line, ':');
                if (v) {
                    snprintf(cpu, sizeof cpu, "%s", v + 2);
                    cpu[strcspn(cpu, "\n")] = '\0';
                }
                break;
            }
        fclose(f);
    }

    /* mounted filesystems: 2nd word of each /proc/mounts line */
    f = fopen("/proc/mounts", "r");
    if (f) {
        char dev[64], dir[64];
        while (fscanf(f, "%63s %63s %*[^\n]", dev, dir) == 2) {
            size_t used = strlen(mounts);
            snprintf(mounts + used, sizeof mounts - used, "%s%s",
                     used ? " " : "", dir);
        }
        fclose(f);
    }

    unsigned long mb = 1024 * 1024 / si.mem_unit;
    char kernel[160], init[64], uptime[32], memory[64], procs[16];
    snprintf(kernel, sizeof kernel, "%s %s", u.sysname, u.release);
    snprintf(init,   sizeof init,   "/init, PID %d (our C program)", getpid());
    snprintf(uptime, sizeof uptime, "%ld min %ld s",
             si.uptime / 60, si.uptime % 60);
    snprintf(memory, sizeof memory, "%lu MiB used / %lu MiB",
             (si.totalram - si.freeram) / mb, si.totalram / mb);
    snprintf(procs,  sizeof procs,  "%d", si.procs);

    n_info = 0;
    snprintf(info[n_info++], sizeof info[0],
             BOLD GREEN "root" RESET "@" BOLD GREEN "%s" RESET
             "  -  " BOLD "Welcome to Mehmet Linux!" RESET, host);
    add_info("OS",        "%s", os);
    add_info2("Kernel",   kernel,   "Arch",   u.machine);
    add_info("Build",     "%s", u.version);
    add_info("Compiler",  "%s", compiler);
    add_info2("Init",     init,     "Shell",  "mehmet# (built into /init)");
    add_info2("Uptime",   uptime,   "Memory", memory);
    add_info("CPU",       "%s (x%ld)", cpu, sysconf(_SC_NPROCESSORS_ONLN));
    add_info2("Processes", procs,   "Mounts", mounts);
    add_info("Boot args", "%s", cmdline);

    /* big banner on top, information below it */
    banner();
    for (int i = 0; i < n_info; i++)
        say("%s\n", info[i]);
    say("\n");
}

/* The kernel's own message log (what `dmesg` shows on Ubuntu). */
static void show_dmesg(void)
{
    int size = klogctl(10, NULL, 0);          /* SYSLOG_ACTION_SIZE_BUFFER */
    if (size <= 0)
        size = 64 * 1024;
    char *buf = malloc(size);
    if (!buf)
        return;
    int n = klogctl(3, buf, size);            /* SYSLOG_ACTION_READ_ALL */
    for (int i = 0; n > 0 && i < n_consoles; i++)
        if (write(consoles[i], buf, n) < 0) { }
    free(buf);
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
            strstr(name, "Power Button"))
            return fd;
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
        "  info      full system and kernel information\n"
        "  hello     run /bin/hello as a new process\n"
        "  dmesg     the kernel's message log\n"
        "  clear     clear the screen\n"
        "  reboot    restart the machine\n"
        "  poweroff  switch the machine off\n"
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
    else if (!strcmp(line, "info"))        show_info();
    else if (!strcmp(line, "hello"))       run_program("/bin/hello");
    else if (!strcmp(line, "dmesg"))       show_dmesg();
    else if (!strcmp(line, "clear"))       say(CLEAR);
    else if (!strcmp(line, "reboot"))      power(RB_AUTOBOOT);
    else if (!strcmp(line, "poweroff"))    power(RB_POWER_OFF);
    else say("unknown command: %s (type help)\n", line);
}

static void prompt(void)
{
    say(BOLD GREEN "mehmet" RESET "# ");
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

    /* 2. consoles and identity */
    open_consoles();
    char host[65];
    if (read_file("/etc/hostname", host, sizeof host) == 0)
        if (sethostname(host, strlen(host)) < 0) { }   /* system call */

    /* With "quiet" on the command line, also stop late kernel messages
     * (new devices etc.) from scribbling over our shell. They are still
     * recorded: type `dmesg`. */
    char cmdline[256];
    if (read_file("/proc/cmdline", cmdline, sizeof cmdline) == 0 &&
        strstr(cmdline, "quiet"))
        klogctl(8, NULL, 1);      /* SYSLOG_ACTION_CONSOLE_LEVEL = 1 */

    /* 3. welcome + system information */
    say(CLEAR);
    show_info();                  /* banner + system information */

    /* 4. our first separate program */
    run_program("/bin/hello");

    /* 6. Ctrl+Alt+Del and the power button */
    struct sigaction sa = { 0 };
    sa.sa_handler = on_sigint;    /* no SA_RESTART: poll() wakes up */
    sigaction(SIGINT, &sa, NULL);
    reboot(RB_DISABLE_CAD);
    int button = open_power_button();

    /* 5. the shell loop: wait for input on any console or the button */
    say("\nType " BOLD "help" RESET " for commands.\n");
    prompt();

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
            prompt();
        }
    }
}
