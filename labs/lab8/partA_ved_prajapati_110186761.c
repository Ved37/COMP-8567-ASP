#include<stdio.h>
#include<stdlib.h>
#include<unistd.h>
#include<fcntl.h>
#include<sys/wait.h>
int main(){
	umask(0222);
	int status; //for waiting the parent
	int fd=open("new.txt",O_CREAT|O_RDWR,0777);
	if(fd==-1){printf("Error in creating file, Exitting\n");return 1;}

	int pid=fork(); //forking to create a child and the process will be done there
	if(pid<0){printf("Error in forking, Exitting\n");return 1;}
	else if(pid==0){ //child process
		if(dup2(fd,1)==-1){ //if the dup fails then, 1 for the STDOUT file descriptor
			printf("Error in redirecting STDOUT, Exitting\n");
			return 1;
		}
		execlp("/bin/ls","ls",NULL); //executing the command now the output goes in the file
		close(fd); //no use so closing file descriptor
	}
	else{
		close(fd); //closing file descriptor
		if(wait(&status)==-1){printf("Parent failed.\n");return 1;}
	}
	return 0;
}
