/* screen.c: init starts /bin/splash and sends it messages */
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>

static FILE *splash;                /* our end of the pipe */

/* mode is "start" or "off" */
void start_splash(const char *mode)
{
    int end[2];

    if (access("/dev/fb0", F_OK) < 0 || pipe(end) < 0)
        return;                     /* no graphics: work without a picture */
    if (fork() == 0) {
        dup2(end[0], 0);            /* the pipe becomes its keyboard */
        close(end[0]);
        close(end[1]);
        execl("/bin/splash", "splash", mode, NULL);
        _exit(1);
    }
    close(end[0]);
    splash = fdopen(end[1], "w");
}

void say(int percent, const char *what, const char *name)
{
    if (splash)
        fprintf(splash, "%d %s %s\n", percent, what, name);
    else
        printf("%s %s\n", what, name);
}

void stop_splash(void)
{
    if (!splash)
        return;
    fclose(splash);                 /* splash sees the end, and stops */
    splash = NULL;
    wait(NULL);
}
