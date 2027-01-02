/* disks.c: find, mount and list the partitions */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/swap.h>

void say(int percent, const char *what, const char *name);  /* in screen.c */

/* The kernel shows the name of a partition in a file in /sys. */
static void get_label(const char *name, char *label)
{
    char path[300], line[128];
    FILE *file;

    label[0] = '\0';
    snprintf(path, sizeof path, "/sys/class/block/%s/uevent", name);
    file = fopen(path, "r");
    while (file && fgets(line, sizeof line, file))
        sscanf(line, "PARTNAME=%63s", label);
    if (file)
        fclose(file);
}

/* disks: list all disks and partitions */
void list_disks(void)
{
    struct dirent **entry;
    int count = scandir("/sys/class/block", &entry, NULL, alphasort);

    for (int i = 0; i < count; i++) {
        char *name = entry[i]->d_name, path[300], label[64];
        unsigned long long sectors = 0;
        FILE *file;

        snprintf(path, sizeof path, "/sys/class/block/%s/size", name);
        file = fopen(path, "r");
        if (file) {
            if (fscanf(file, "%llu", &sectors) == 1 && sectors > 0) {
                get_label(name, label);
                printf("%-5s %6llu MB  %s\n", name, sectors / 2048, label);
            }
            fclose(file);
        }
        free(entry[i]);
    }
}

/* "boot" -> "/dev/vda2" */
static int find_partition(const char *wanted, char *device, size_t size)
{
    DIR *folder = opendir("/sys/class/block");
    struct dirent *entry;
    char label[64];
    int found = 0;

    while (folder && !found && (entry = readdir(folder))) {
        get_label(entry->d_name, label);
        if (!strcmp(label, wanted)) {
            snprintf(device, size, "/dev/%s", entry->d_name);
            found = 1;
        }
    }
    if (folder)
        closedir(folder);
    return found;
}

/* go through /etc/fstab: start = 1 at the start, 0 at power off */
static void read_fstab(int start)
{
    char line[256], what[64], where[64], type[16], device[300];
    FILE *file = fopen("/etc/fstab", "r");
    int bad;

    if (!file)
        return;                         /* the live system has none */
    while (fgets(line, sizeof line, file)) {
        if (sscanf(line, "PARTLABEL=%63s %63s %15s", what, where, type) != 3)
            continue;
        if (!strcmp(where, "/"))        /* the kernel did this one */
            continue;
        if (!find_partition(what, device, sizeof device)) {
            printf("fstab: there is no partition %s\n", what);
            continue;
        }
        say(strcmp(type, "swap") ? 50 : 80, start ? "Starting" : "Stopping", what);
        if (!strcmp(type, "swap"))
            bad = start ? swapon(device, 0) : swapoff(device);
        else
            bad = start ? mount(device, where, type, 0, NULL) : umount(where);
        if (bad)
            printf("fstab: %s: %s\n", what, strerror(errno));
    }
    fclose(file);
}

void mount_disks(void)
{
    read_fstab(1);
}

void unmount_disks(void)
{
    read_fstab(0);
    mount(NULL, "/", NULL, MS_REMOUNT | MS_RDONLY, NULL);   /* lock "/" */
}
