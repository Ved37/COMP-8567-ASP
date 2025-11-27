#include<stdio.h>
#include<stdlib.h>
#include<unistd.h>
#include<fcntl.h>
#include<sys/wait.h>

int main(){
	int fd1[2],fd2[2];//two file descriptors for read and write end of two pipes
	int pid1,pid2,pid3; //three pids for three forks
	//pipe 1
	if(pipe(fd1)==-1){printf("Pipe Failed, Exitting\n");return 1;}

	//pipe 2
	if(pipe(fd2)==-1){printf("Pipe Failed, Exitting\n");return 1;}

	//first fork
	pid1=fork();
	if(pid1<0){printf("Fork failed, Exitting\n");return 1;}
	else if(pid1==0){ //child process
		close(fd1[0]); //closing read end for pipe1
		close(fd2[0]); //closing read end for pipe2
		close(fd2[1]); //closing write end for pipe2

		dup2(fd1[1],1); //redirecting STDOUT to fd1 to read from the executed command

		execlp("grep","grep","2026","sample.txt",NULL);
		exit(1);
	}

	//second fork
	pid2=fork();
	if(pid2<0){printf("Fork failed, Exitting\n");return 1;}
	else if(pid2==0){ //child process
		close(fd1[1]); //closing write end for pipe1
		close(fd2[0]); //closing read end for pipe2

		dup2(fd1[0],0); //redirecting STDIN to fd1 to read from the input of the previous command
		close(fd1[0]); //closing read end for pipe1

		dup2(fd2[1],1); //redirecting STDOUT to fd2 to write end to write into wc command
		close(fd2[1]); //closing write end for pipe2
		execlp("wc","wc",NULL);
		exit(1);
	}

	//third fork
	pid3=fork();
	if(pid3<0){printf("Fork failed, Exitting\n");return 1;}
	else if(pid3==0){ //child process
		close(fd1[0]); //closing read end for pipe1
		close(fd1[1]); //closing write end for pipe1
		close(fd2[1]); //closing write end for pipe2

		dup2(fd2[0],0); //redirecting STDIN to fd2 to read from the executed command

		execlp("wc","wc","-w",NULL);
		exit(1);
	}
	//close everything so now no use
	close(fd1[0]); //closing read end for pipe1
	close(fd1[1]); //closing write end for pipe1
	close(fd2[0]); //closing read end for pipe2
	close(fd2[1]); //closing write end for pipe2


	waitpid(pid1,NULL,0); //parent exitting normally
	waitpid(pid2,NULL,0); //parent exitting normally
	waitpid(pid3,NULL,0); //parent exitting normally
	return 0;
}
