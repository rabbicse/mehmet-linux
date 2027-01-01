/* /bin/ls: show the files in folders, like ls on Ubuntu (a small one).
 *
 *   ls [-alAh1rtSd] [FILE or FOLDER ...]
 *
 * A folder is a list of names (opendir, readdir). Everything else about a
 * file, such as its size and owner, comes from lstat(). */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/stat.h>

#define USER    "mehmet"        /* the same name and number as in init.c */
#define USER_ID 1000

#define NORMAL  "\033[0m"
#define FOLDER  "\033[1;36m"    /* folders: the theme's colour, easy to read */
#define LINK    "\033[1;35m"    /* links */
#define GREEN   "\033[1;32m"    /* programs */

/* the options: 1 = the letter was given */
static int all, almost_all, long_list, human, one, reverse, by_time, by_size, folder_itself;
static int problems;

struct file {
    char *name;
    char *path;                 /* folder + name, for lstat and readlink */
    struct stat s;
};

/* ---- order ---- */

static int compare(const void *a, const void *b)
{
    const struct file *x = a, *y = b;
    int r = 0;

    if (by_time) {              /* newest first: seconds, then nanoseconds */
        r = (y->s.st_mtime > x->s.st_mtime) - (y->s.st_mtime < x->s.st_mtime);
        if (!r)
            r = (y->s.st_mtim.tv_nsec > x->s.st_mtim.tv_nsec)
              - (y->s.st_mtim.tv_nsec < x->s.st_mtim.tv_nsec);
    }
    else if (by_size)           /* biggest first */
        r = (y->s.st_size > x->s.st_size) - (y->s.st_size < x->s.st_size);
    if (!r)
        r = strcmp(x->name, y->name);
    return reverse ? -r : r;
}

/* ---- one name ---- */

/* How wide is a text on the screen? A letter like "é" is 2 bytes or more,
 * but only one place. The extra bytes look like 10xxxxxx. */
static int width_of(const char *s)
{
    int n = 0;

    for (; *s; s++)
        n += (*s & 0xC0) != 0x80;
    return n;
}

/* the name, in colour when it goes to a screen (not into a file) */
static void print_name(const struct file *f)
{
    const char *colour = S_ISDIR(f->s.st_mode) ? FOLDER
                       : S_ISLNK(f->s.st_mode) ? LINK
                       : S_ISREG(f->s.st_mode) && f->s.st_mode & 0111 ? GREEN : NULL;

    if (colour && isatty(1))
        printf("%s%s" NORMAL, colour, f->name);
    else
        printf("%s", f->name);
}

/* as many columns as fit, read from top to bottom, like the real ls */
static void print_columns(const struct file *f, int n)
{
    struct winsize w;
    int screen = 80, widest = 0, columns, rows;

    if (!isatty(1)) {
        one = 1;
    } else if (ioctl(1, TIOCGWINSZ, &w) == 0 && w.ws_col) {
        screen = w.ws_col;
    }
    for (int i = 0; i < n; i++)
        if (width_of(f[i].name) > widest)
            widest = width_of(f[i].name);
    columns = one ? 1 : (screen + 2) / (widest + 2);
    if (columns < 1)
        columns = 1;
    rows = (n + columns - 1) / columns;

    for (int r = 0; r < rows; r++) {
        for (int i = r; i < n; i += rows) {
            print_name(&f[i]);
            if (i + rows < n)
                printf("%*s", widest + 2 - width_of(f[i].name), "");
        }
        printf("\n");
    }
}

/* ---- the long list: ls -l ---- */

/* "drwxr-xr-x": the kind, then what the owner, the group and others may do */
static void print_rights(mode_t m)
{
    char s[] = "?rwxrwxrwx";

    s[0] = S_ISDIR(m) ? 'd' : S_ISLNK(m) ? 'l' : S_ISCHR(m) ? 'c'
         : S_ISBLK(m) ? 'b' : S_ISFIFO(m) ? 'p' : S_ISSOCK(m) ? 's' : '-';
    for (int i = 0; i < 9; i++)
        if (!(m & (0400 >> i)))
            s[i + 1] = '-';
    printf("%s", s);
}

/* We have no /etc/passwd. Our system knows two users. */
static void print_owner(unsigned id)
{
    if (id == 0)
        printf(" %-6s", "root");
    else if (id == USER_ID)
        printf(" %-6s", USER);
    else
        printf(" %-6u", id);
}

/* 1536 -> "1.5K" with -h */
static void print_size(long long size)
{
    const char *unit = "KMGT";
    double v = size;
    char text[32];

    if (!human || size < 1024) {
        printf(" %9lld", size);
        return;
    }
    for (v /= 1024; v >= 1024 && unit[1]; v /= 1024)
        unit++;
    snprintf(text, sizeof text, v < 10 ? "%.1f%c" : "%.0f%c", v, *unit);
    printf(" %9s", text);
}

static void print_long(const struct file *f)
{
    char when[32], target[512];
    time_t age = time(NULL) - f->s.st_mtime;
    ssize_t len;

    print_rights(f->s.st_mode);
    printf(" %2lu", (unsigned long)f->s.st_nlink);
    print_owner(f->s.st_uid);
    print_owner(f->s.st_gid);
    print_size(f->s.st_size);
    /* an old file shows the year, a newer one the time */
    strftime(when, sizeof when, age > 182 * 86400 || age < 0 ? "%b %e  %Y" : "%b %e %H:%M",
             localtime(&f->s.st_mtime));
    printf(" %s ", when);
    print_name(f);
    if (S_ISLNK(f->s.st_mode) && (len = readlink(f->path, target, sizeof target - 1)) > 0) {
        target[len] = 0;
        printf(" -> %s", target);
    }
    printf("\n");
}

/* ---- lists of files ---- */

static void print_list(struct file *f, int n)
{
    qsort(f, n, sizeof *f, compare);
    if (long_list)
        for (int i = 0; i < n; i++)
            print_long(&f[i]);
    else if (n)
        print_columns(f, n);
}

/* put one file at the end of a list. 0 = it does not exist */
static int add(struct file **list, int *n, const char *name, const char *path)
{
    struct file f;

    if (lstat(path, &f.s) < 0) {
        fprintf(stderr, "ls: %s: %s\n", path, strerror(errno));
        problems = 1;
        return 0;
    }
    f.name = strdup(name);
    f.path = strdup(path);
    *list = realloc(*list, (*n + 1) * sizeof f);
    if (!*list || !f.name || !f.path) {
        fprintf(stderr, "ls: out of memory\n");
        exit(2);
    }
    (*list)[(*n)++] = f;
    return 1;
}

static void list_folder(const char *folder)
{
    struct file *list = NULL;
    struct dirent *e;
    long long blocks = 0;
    int n = 0;
    DIR *d = opendir(folder);

    if (!d) {
        fprintf(stderr, "ls: %s: %s\n", folder, strerror(errno));
        problems = 1;
        return;
    }
    while ((e = readdir(d))) {
        char path[4096];
        int dots = !strcmp(e->d_name, ".") || !strcmp(e->d_name, "..");

        if (e->d_name[0] == '.' && !all && !(almost_all && !dots))
            continue;                       /* a hidden file */
        snprintf(path, sizeof path, "%s/%s", folder, e->d_name);
        if (add(&list, &n, e->d_name, path))
            blocks += list[n - 1].s.st_blocks;
    }
    closedir(d);
    if (long_list)
        printf("total %lld\n", blocks / 2);     /* in KiB */
    print_list(list, n);
    for (int i = 0; i < n; i++) {
        free(list[i].name);
        free(list[i].path);
    }
    free(list);
}

int main(int argc, char **argv)
{
    struct file *files = NULL, *folders = NULL;
    int n_files = 0, n_folders = 0, names = 0, option;

    while ((option = getopt(argc, argv, "aAlh1rtSd")) != -1)
        switch (option) {
        case 'a': all = 1; break;
        case 'A': almost_all = 1; break;
        case 'l': long_list = 1; break;
        case 'h': human = 1; break;
        case '1': one = 1; break;
        case 'r': reverse = 1; break;
        case 't': by_time = 1; break;
        case 'S': by_size = 1; break;
        case 'd': folder_itself = 1; break;
        default:
            fprintf(stderr,
                    "usage: ls [-aAlh1rtSd] [FILE...]\n"
                    "  -a  also hidden files    -A  the same, without . and ..\n"
                    "  -l  long list            -h  sizes like 1.5K (with -l)\n"
                    "  -t  newest first         -S  biggest first\n"
                    "  -r  other way round      -1  one name on each line\n"
                    "  -d  a folder itself, not what is in it\n");
            return 2;
        }

    /* first sort the names we got into files and folders */
    for (int i = optind; i < argc || (i == optind && optind == argc); i++) {
        const char *path = i < argc ? argv[i] : ".";    /* "." = here */
        struct stat s;

        names++;
        /* stat() follows a link: "ls link-to-a-folder" shows the folder */
        if (!folder_itself && stat(path, &s) == 0 && S_ISDIR(s.st_mode))
            add(&folders, &n_folders, path, path);
        else
            add(&files, &n_files, path, path);
    }

    print_list(files, n_files);
    qsort(folders, n_folders, sizeof *folders, compare);
    for (int i = 0; i < n_folders; i++) {
        if (n_files || i)
            printf("\n");
        if (names > 1)
            printf("%s:\n", folders[i].name);
        list_folder(folders[i].path);
    }
    return problems ? 2 : 0;
}
