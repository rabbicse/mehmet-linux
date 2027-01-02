/* init.c: process number 1, and the prompt of Linux by Hand */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include <sys/wait.h>

void list_disks(void);          /* these three are in disks.c */
void mount_disks(void);
void unmount_disks(void);
void start_splash(const char *mode);    /* and these are in screen.c */
void say(int percent, const char *what, const char *name);
void stop_splash(void);

/* info: what is this computer? */
static void info(void)
{
    struct utsname name;
    struct sysinfo mem;

    uname(&name);
    sysinfo(&mem);
    printf("Kernel : %s %s\n", name.sysname, name.release);
    printf("Memory : %lu MB, %lu MB free\n",
           mem.totalram * mem.mem_unit >> 20, mem.freeram * mem.mem_unit >> 20);
    printf("Running: for %ld seconds\n", mem.uptime);
    printf("Swap   : %lu MB\n", mem.totalswap * mem.mem_unit >> 20);
}

/* cat FILE: print a file, letter by letter */
static void cat(const char *path)
{
    FILE *file = fopen(path, "r");
    int letter;

    if (!file) {
        printf("cat: %s: %s\n", path, strerror(errno));
        return;
    }
    while ((letter = fgetc(file)) != EOF)
        putchar(letter);
    fclose(file);
}

/* write FILE SOME WORDS: put the words into a file */
static void write_file(char **word, int count)
{
    FILE *file = fopen(word[1], "w");

    if (!file) {
        printf("write: %s: %s\n", word[1], strerror(errno));
        return;
    }
    for (int i = 2; i < count; i++)
        fprintf(file, "%s ", word[i]);
    fprintf(file, "\n");
    fclose(file);
}

/* poweroff and reboot */
static void power(int how)
{
    sync();                                 /* save everything first */
    start_splash("off");
    say(20, "Saving", "your files");
    unmount_disks();
    say(100, "Goodbye!", "");
    stop_splash();
    reboot(how);
}

/* any other word: run the program /bin/WORD */
static void run(char **word)
{
    char path[200];
    pid_t child;

    snprintf(path, sizeof path, "/bin/%s", word[0]);
    child = fork();                         /* now there are two of us */
    if (child == 0) {                       /* I am the copy */
        setsid();
        ioctl(0, TIOCSCTTY, 1);             /* Ctrl+C stops me, not the shell */
        execv(path, word);                  /* I become the program */
        printf("%s: %s\n", word[0], errno == ENOENT
               ? "command not found. Type: help" : strerror(errno));
        fflush(stdout);
        _exit(1);
    }
    while (wait(NULL) != child)             /* I am the shell: I wait */
        ;
}

int main(void)
{
    char line[256], *word[32];

    mount("dev",  "/dev",  "devtmpfs", 0, NULL);
    mount("proc", "/proc", "proc",     0, NULL);
    mount("sys",  "/sys",  "sysfs",    0, NULL);
    start_splash("start");
    say(20, "Starting", "Linux");
    mount_disks();
    say(100, "Welcome!", "");
    stop_splash();

    printf("\nWelcome to Linux by Hand! Type: help\n");
    for (;;) {
        printf("\n# ");                     /* 1. print the prompt */
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin)) {   /* 2. wait for a line */
            clearerr(stdin);
            continue;
        }

        int count = 0;                      /* cut the line into words */
        for (char *w = strtok(line, " \t\n"); w && count < 31; w = strtok(NULL, " \t\n"))
            word[count++] = w;
        word[count] = NULL;
        if (count == 0)
            continue;

        /* 3. do what the first word says */
        if (!strcmp(word[0], "help"))
            printf("Commands: info, cat, write, reboot, poweroff\n"
                   "Programs: type ls /bin to see them\n");
        else if (!strcmp(word[0], "info"))
            info();
        else if (!strcmp(word[0], "disks"))
            list_disks();
        else if (!strcmp(word[0], "cat") && count > 1)
            cat(word[1]);
        else if (!strcmp(word[0], "write") && count > 2)
            write_file(word, count);
        else if (!strcmp(word[0], "reboot"))
            power(RB_AUTOBOOT);
        else if (!strcmp(word[0], "poweroff"))
            power(RB_POWER_OFF);
        else
            run(word);
    }                                       /* 4. and again */
}
