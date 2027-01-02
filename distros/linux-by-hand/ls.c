/* ls.c: show what is in a folder.    ls [-a] [-l] [FOLDER] */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

static int all, details;                    /* the options -a and -l */

/* print one name */
static void show(const char *path, const char *name)
{
    struct stat file;

    if (lstat(path, &file)) {               /* ask the kernel about it */
        printf("ls: %s: %s\n", path, strerror(errno));
        return;
    }
    if (details) {                          /* what it is, rights, size */
        putchar(S_ISDIR(file.st_mode) ? 'd' : S_ISLNK(file.st_mode) ? 'l' : '-');
        for (int i = 0; i < 9; i++)
            putchar(file.st_mode & (0400 >> i) ? "rwx"[i % 3] : '-');
        printf(" %10lld  ", (long long)file.st_size);
    }
    printf("%s%s%s", name, S_ISDIR(file.st_mode) ? "/" : "", details ? "\n" : "  ");
}

int main(int argc, char **argv)
{
    struct dirent **list;
    char path[4096];
    int option, count;

    while ((option = getopt(argc, argv, "al")) != -1) {
        if (option == 'a')
            all = 1;
        else if (option == 'l')
            details = 1;
        else
            return 1;                       /* an option that we don't know */
    }
    const char *folder = optind < argc ? argv[optind] : ".";    /* "." = here */

    count = scandir(folder, &list, NULL, alphasort);    /* all names, sorted */
    if (count < 0 && errno == ENOTDIR)
        show(folder, folder);               /* it is a file, not a folder */
    else if (count < 0) {
        printf("ls: %s: %s\n", folder, strerror(errno));
        return 1;
    }
    for (int i = 0; i < count; i++) {
        if (list[i]->d_name[0] == '.' && !all)
            continue;                       /* names with a dot are hidden */
        snprintf(path, sizeof path, "%s/%s", folder, list[i]->d_name);
        show(path, list[i]->d_name);
    }
    if (!details)
        printf("\n");
    return 0;
}
