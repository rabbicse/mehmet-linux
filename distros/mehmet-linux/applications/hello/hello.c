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
    printf("Welcome to Mehmet's World!\n");
    printf("I am Mehmet\n");    printf("Process ID %d.\n", getpid());
    printf("Process %d => that is /init.\n", getppid());
    return 0;   /* exit status 0 = success, reported back to /init */
}
