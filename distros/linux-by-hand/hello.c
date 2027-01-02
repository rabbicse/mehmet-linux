#include <stdio.h>
#include <unistd.h>

int main(void)
{
    printf("Hello from C! I am process %d, started by process %d.\n",
           getpid(), getppid());
    for (int i = 3; i > 0; i--) {
        printf("%d ...\n", i);
        sleep(1);
    }
    printf("Goodbye!\n");
    return 0;
}
