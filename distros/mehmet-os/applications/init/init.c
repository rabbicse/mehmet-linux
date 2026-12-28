/* /init: the first program (PID 1). Mounts /dev /proc /sys and
 * the partitions in /etc/fstab, then runs one shell on the screen and
 * one on the serial port.
 *
 * There are two users, like on Ubuntu:
 *   root     number 0, may do everything
 *   mehmet   number 1000, may only change files in /home/mehmet     */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/swap.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include <sys/vfs.h>
#include <sys/wait.h>

#define USER     "mehmet"       /* the normal user. Change it to your name! */
#define USER_ID  1000           /* Ubuntu gives the first user 1000 too */

/* ---- the splash screen ----
 * /bin/splash draws it. We tell it what we are doing, through a pipe:
 * what we write into pipe_in, it reads as its normal input. */
static int pipe_out = -1, pipe_in = -1;
static pid_t splash_pid;

static void splash_start(const char *what)
{
    int p[2];

    if (pipe(p) < 0)
        return;
    splash_pid = fork();
    if (splash_pid == 0) {
        dup2(p[0], 0);
        close(p[0]);
        close(p[1]);
        execl("/bin/splash", "splash", what, NULL);
        _exit(1);
    }
    /* We keep the reading end open too. Without a reader, a write would
     * kill us, for example when /bin/splash is missing. */
    pipe_out = p[0];
    pipe_in  = p[1];
}

/* show a message and the progress: say(55, "Mounting", "/boot") */
static void say(int percent, const char *text, const char *more)
{
    if (pipe_in >= 0)
        dprintf(pipe_in, "%d %s%s%s\n", percent, text, *more ? " " : "", more);
}

/* no more messages: wait until the picture is finished */
static void splash_end(void)
{
    if (pipe_in < 0)
        return;
    close(pipe_in);
    close(pipe_out);
    pipe_in = pipe_out = -1;
    waitpid(splash_pid, NULL, 0);
}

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
 * live.c removes /etc/fstab in the live system, so nothing happens there. */
static void fstab(int start)
{
    char line[256], what[64], where[64], type[16], dev[300];
    FILE *f = fopen("/etc/fstab", "r");
    int bad, percent = start ? 25 : 30;

    while (f && fgets(line, sizeof line, f)) {
        if (line[0] == '#' || sscanf(line, "%63s %63s %15s", what, where, type) != 3)
            continue;
        if (!strcmp(where, "/"))            /* the kernel did this one */
            continue;
        percent += percent < 80 ? 25 : 0;
        if (!strcmp(type, "swap"))
            say(percent, start ? "Switching on" : "Switching off", "swap");
        else
            say(percent, start ? "Mounting" : "Unmounting", where);
        if (strncmp(what, "PARTLABEL=", 10) || !find_part(what + 10, dev, sizeof dev)) {
            printf("fstab: cannot find %s\n", what);
            say(percent, "Cannot find", what);
            continue;
        }
        if (!strcmp(type, "swap"))
            bad = start ? swapon(dev, 0) : swapoff(dev);
        else
            bad = start ? mount(dev, where, type, 0, NULL) : umount(where);
        if (bad) {
            printf("fstab: %s: %s\n", what, strerror(errno));
            say(percent, "Problem with", what);
        }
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
        if (sectors && strncmp(e[i]->d_name, "sr", 2)       /* not the CD drive */
                    && strncmp(e[i]->d_name, "loop", 4))    /* not a file */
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
    printf("System : Mehmet OS (%s)\n", u.machine);
    printf("Kernel : %s %s\n", u.sysname, u.release);
    printf("User   : %s\n", getuid() == 0 ? "root" : USER);
    printf("Memory : %lu MiB\n", s.totalram * s.mem_unit >> 20);
    printf("Swap   : %lu MiB\n", s.totalswap * s.mem_unit >> 20);
    /* 0xEF53 is the "magic number" of ext4 */
    printf("Root   : %s\n", f.f_type == 0xEF53
           ? "hard disk (ext4), files are kept"
           : "live system, your files are lost at power off");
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
    splash_start("off");        /* the picture is there while we work */
    say(20, "Saving your files", "");
    sync();
    fstab(0);                   /* swap off, unmount /boot */
    say(100, how == RB_AUTOBOOT ? "Restarting ..." : "Goodbye!", "");
    splash_end();
    sync();                     /* save the rest, then lock "/" */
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
        signal(SIGINT, SIG_DFL);        /* Ctrl+C may stop it */
        execv(path, arg);
        printf("%s: command not found. Type: help\n", arg[0]);
        fflush(stdout);
        _exit(127);
    }
    waitpid(pid, NULL, 0);
}

/* What the shell cannot do itself, it asks session() to do. It ends, and
 * the number it returns says what it wants. */
enum { LEAVE, BE_ROOT, REBOOT, POWER_OFF, NO_TERMINAL };

/* Read commands and run them. root = 1: as root. root = 0: as USER. */
static void shell(int root)
{
    char line[256], *arg[32];
    int n;

    /* Give up all rights of root. The order is important: after setuid()
     * we are not allowed to do the others. There is no way back. */
    if (!root && (setgroups(0, NULL) || setgid(USER_ID) || setuid(USER_ID))) {
        perror("cannot become " USER);
        _exit(LEAVE);
    }
    if (chdir(root ? "/root" : "/home/" USER))
        perror("home folder");

    for (;;) {
        /* # means: careful, you are root. $ is a normal user. */
        printf(root ? "\nroot# " : "\n" USER "$ ");
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin)) {
            if (ferror(stdin))          /* this PC has no serial port */
                _exit(NO_TERMINAL);
            sleep(1);                   /* Ctrl+D: the same as "exit" */
            _exit(LEAVE);
        }

        /* cut the line into words */
        n = 0;
        for (char *w = strtok(line, " \t\r\n"); w && n < 31; w = strtok(NULL, " \t\r\n"))
            arg[n++] = w;
        arg[n] = NULL;
        if (n == 0)
            continue;

        if      (!strcmp(arg[0], "help"))
            printf("info  disks  ls [DIR]  cat FILE  write FILE TEXT  reboot  poweroff\n"
                   "su: become root    exit: be " USER " again\n"
                   "Programs in /bin work too. Look with: ls /bin\n");
        else if (!strcmp(arg[0], "info"))             info();
        else if (!strcmp(arg[0], "disks"))            disks();
        else if (!strcmp(arg[0], "ls"))               ls(n > 1 ? arg[1] : "/");
        else if (!strcmp(arg[0], "cat") && n > 1)     cat(arg[1]);
        else if (!strcmp(arg[0], "write") && n > 2)   write_file(arg, n);
        else if (!strcmp(arg[0], "su"))               _exit(BE_ROOT);
        else if (!strcmp(arg[0], "exit"))             _exit(LEAVE);
        else if (!strcmp(arg[0], "reboot"))           _exit(REBOOT);
        else if (!strcmp(arg[0], "poweroff"))         _exit(POWER_OFF);
        else                                          run(arg);
        fflush(stdout);
    }
}

/* One screen or serial port. This process stays root and waits. The shell
 * is another process, so it can give up its rights and we keep ours.
 * install = 1: start the installer first. */
static void session(const char *tty, int install)
{
    int fd, status, root = 0;

    setsid();
    fd = open(tty, O_RDWR);
    if (fd < 0)
        _exit(1);
    ioctl(fd, TIOCSCTTY, 0);    /* this terminal belongs to us */
    dup2(fd, 0);                /* 0 = input, 1 = output, 2 = errors */
    dup2(fd, 1);
    dup2(fd, 2);

    signal(SIGINT, SIG_IGN);    /* Ctrl+C must not stop the shell */

    printf("\nWelcome to Mehmet OS! Type: help\n\n");
    if (fork() == 0) {          /* show the info as the normal user */
        if (setgid(USER_ID) == 0 && setuid(USER_ID) == 0)
            info();
        fflush(stdout);
        _exit(0);
    }
    wait(NULL);

    if (install) {              /* chosen in the menu of the ISO */
        char *arg[] = { "install", NULL };

        printf("\n");
        fflush(stdout);
        run(arg);
    }

    for (;;) {
        fflush(stdout);         /* or the copy prints it a second time */
        if (fork() == 0)
            shell(root);
        wait(&status);
        status = WIFEXITED(status) ? WEXITSTATUS(status) : LEAVE;

        if (status == NO_TERMINAL)
            _exit(0);
        if (status == REBOOT)
            power(RB_AUTOBOOT);
        if (status == POWER_OFF)
            power(RB_POWER_OFF);
        root = status == BE_ROOT;
    }
}

/* Make the home folders, if this is the first start. 0700 means: only
 * the owner can look inside. */
static void make_homes(void)
{
    mkdir("/root", 0700);
    chmod("/root", 0700);
    mkdir("/home", 0755);
    if (mkdir("/home/" USER, 0700) == 0 && chown("/home/" USER, USER_ID, USER_ID))
        perror("/home/" USER);
}

int main(int argc, char **argv)
{
    /* the menu of the ISO can give us the word "install" */
    int install = argc > 1 && !strcmp(argv[1], "install");
    const char *tty[] = { "/dev/tty1", "/dev/ttyS0" };  /* screen, serial */

    mount("dev",  "/dev",  "devtmpfs", 0, NULL);
    mount("proc", "/proc", "proc",     0, NULL);
    mount("sys",  "/sys",  "sysfs",    0, NULL);

    /* the picture and the real work, both at the same time */
    struct utsname u;
    uname(&u);
    splash_start("boot");
    say(20, "Started Linux", u.release);
    if (access("/etc/fstab", R_OK) == 0)
        fstab(1);
    else
        say(60, "Live system: this PC is not changed", "");
    make_homes();
    say(90, "Starting the prompt", "");
    say(100, "Welcome!", "");
    splash_end();

    for (int i = 0; i < 2; i++)
        if (fork() == 0)
            session(tty[i], install && i == 0);

    /* PID 1 must never end. It also cleans up processes that ended. */
    for (;;)
        if (wait(NULL) < 0)
            pause();
}
