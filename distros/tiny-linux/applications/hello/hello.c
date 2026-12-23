#include <stdio.h>
#include <unistd.h>

int main(void)
{
    printf("Hello World from Mehmet Linux!\n");
    printf("I am process %d, started by process %d.\n", getpid(), getppid());
    return 0;
}