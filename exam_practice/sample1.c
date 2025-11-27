// boiler plate code of c languagr
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
int main()
{
    int pid1, pid2, pid3, pid4;

    pid1 = fork();

    pid2 = fork();

    pid3 = fork();

    pid4 = fork();

    if (pid1 == 0 || pid2 == 0 || pid3 == 0 || pid4 == 0)
    {

        exit(0);
    }

    else

    {

        for (;;)
            ;
    }
    // Return success
    return 0;
}