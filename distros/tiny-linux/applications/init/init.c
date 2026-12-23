/* /init: the first program (PID 1). Mounts /dev /proc /sys, then runs
 * one shell on the screen and one on the serial port. */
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
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include <sys/vfs.h>
#include <sys/wait.h>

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

static void power(int how)
{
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
            printf("info  ls [DIR]  cat FILE  write FILE TEXT  reboot  poweroff\n"
                   "Programs in /bin work too. Look with: ls /bin\n");
        else if (!strcmp(arg[0], "info"))             info();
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

    for (int i = 0; i < 2; i++)
        if (fork() == 0)
            shell(tty[i]);

    /* PID 1 must never end. It also cleans up processes that ended. */
    for (;;)
        if (wait(NULL) < 0)
            pause();
}