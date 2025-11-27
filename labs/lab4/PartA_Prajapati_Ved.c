#include <stdio.h>
#include <stdlib.h>
#include <unistd.h> //for process execution
#include <sys/wait.h> //for wait sys call

int main() {
    pid_t pid1, pid2, pid1_1; //process ids
    int status; //status of wait
    pid_t waited_pid; //waiting signal
    
    printf("This is the MAIN process with PID=%d and PPID=%d\n", getpid(), getppid());
    
    // First fork function 
    pid1 = fork();
    
    if (pid1 < 0) {
        perror("First fork failed"); //fork failed
        exit(1);//exits the program
    }
    else if (pid1 == 0) {
        printf("This is the CHILD1 process with PID=%d and PPID=%d\n", getpid(), getppid());
        pid2 = fork(); //create a grandchild
        
        if (pid2 < 0) {
            perror("Second fork failed in Child1"); //fork failed
            exit(1); //exit the process
        }
        else if (pid2 == 0) {
            printf("This is the GRANDCHILD process with PID=%d and PPID=%d\n", getpid(), getppid()); //this is the grandchild printed
            sleep(2);
            printf("Grandchild finished execution\n");
            exit(0);
        }
        else {
            waited_pid = wait(&status); //waits for the grandshild
            printf("Child1 resumed execution and was waiting for %d\n", waited_pid);
            
            printf("Child1 finishing execution\n");
            exit(0);
        }
    }
    else {
        // This is the Main process 
        pid2 = fork(); //second child

        if (pid2 < 0) {
            perror("Second fork failed in Main");  //if there is an error
            exit(1);
        }
        else if (pid2 == 0) {
            // This is Child2 process
            printf("This is the CHILD2 process with PID=%d and PPID=%d\n", getpid(), getppid());
            
	    printf("Child2 finishing execution\n");
            exit(0);
        }
        else {
            // Main process waits for either Child1 or Child2 to complete
            // wait() returns the PID of the first child that terminates
            waited_pid = wait(&status);
            printf("Main resumed execution and was waiting for %d\n", waited_pid);
            
            // Wait for the remaining child to complete
            waited_pid = wait(&status);
            printf("Main waited for second child: %d\n", waited_pid);
            
            printf("Main process finishing execution\n");
        }
    }
    
    return 0;
}
