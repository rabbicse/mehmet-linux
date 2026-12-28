#include <stdio.h>
#include <unistd.h>

int main(void)
{
    printf("Hello World from Mehmet Linux!\n");
    printf("I am process %d, started by process %d.\n", getpid(), getppid());

    printf("\nThis is C, a programming language that looks like a strict grandfather, /init!\n"
           "Before I ran it, I ran asm (assembly), a programming language that rules,\n"
           "then falls a lot, all because of Fortran %d.\n", getpid());
    
    return 0;
}