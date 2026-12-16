/*
 * Mehmet Linux - /bin/hello
 *
 * The classic first program. What makes it interesting here: it is NOT
 * part of the kernel and NOT part of /init. /init starts it as a brand
 * new process with fork() + execve(), exactly how every shell runs
 * every command you type.
 */
#include <stdio.h>
#include <unistd.h>

int main(void)
{
    printf("Hello, World!\n");
    printf("  I am /bin/hello, process ID %d.\n", getpid());
    printf("  My parent is process %d (that is /init).\n", getppid());
    return 0;   /* exit status 0 = success, reported back to /init */
}
