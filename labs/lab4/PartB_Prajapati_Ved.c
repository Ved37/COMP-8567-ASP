#include <stdio.h>
#include <stdlib.h>
#include <unistd.h> //for process exex
#include <sys/wait.h> //for wait calls
#include <string.h> //for string manipulation
#include <fcntl.h> //for file creation

int main() {
    pid_t pid1, pid2;
    int status;
    pid_t waited_pid;
    //before fork we make a new file
    int file_op;
    umask(0000); //first umask to set admin permission
    file_op=open("new.txt", O_CREAT | O_RDWR ,0777); //create new file
    if(file_op==-1){printf("failed to create file");return 1;}//print and exit if error

    printf("This is the MAIN process with PID=%d and PPID=%d\n", getpid(), getppid());
    
    // First fork function 
    pid1 = fork();
    
    if (pid1 < 0) {
        perror("First fork failed"); //fork failed
        exit(1);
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
	    //writing in the file
	    char *buff1="Hello from child2";
	    char *buff2="Hello from grandchild";
            int w1=write(file_op,&buff1,sizeof(buff1));
	    if(w1==-1){printf("failed to write in file");return 1;}//print and exit if error
	    int w2=write(file_op,&buff2,sizeof(buff1));
	    if(w2==-1){printf("failed to write in file");return 1;}//print and exit if error
            
            // Wait for the remaining child to complete
            waited_pid = wait(&status);
            printf("Main waited for second child: %d\n", waited_pid);
            
            printf("Main process finishing execution\n");
        }
    }
    
    return 0;
}
