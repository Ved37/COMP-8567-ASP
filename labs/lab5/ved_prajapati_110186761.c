#include<stdio.h> //for general c purpose
#include<stdlib.h> //for standarad lib funcitons
#include<unistd.h> //for fork and wait calls

int main(){
	pid_t c1=fork(); //first fork statemtent for c1 and parent main
	if(c1==0){ //if fork successfull
		pid_t gc1=fork(); //grand child 1 created and its parent child 1
		if(gc1==0){ //if fork successfull
			printf("GC1 will now differenciate.\n");
			//changing directory
			if(chdir("/home/prajap6i/chapter5/GC1")==0){//checks if directory successfully changed
				char *args[4]={"ls","-1","/home/prajap6i/chapter5/GC1",NULL}; //specifying the whole command
				execvp("ls",args); //executing the commandprintf("Error in changing directory.\n");
			}
			else{ //if change directory not successfull
				printf("Error in changing directory.\n");
				exit(1); //error exit
			}
		}
		else if(gc1>0){ //space of child1 process which is parent of gc1
			int status; //status variable
			printf("C1 is waiting for GC1.\n"); //waiting for gc1
			waitpid(gc1,&status,0); //waiting and then exit
		}
		else{
			printf("Fork failed,exitting program.\n");
			exit(1); //error exit, not fork exit
		}
	}
	else if(c1>0){
		pid_t c2=fork(); //forking for second child created, parent is main

		if(c2==0){ //if fork successfull
			pid_t gc2=fork(); //grand child 2 created and its parent child 2
			if(gc2==0){ //if fork successfull
				printf("GC2 will now differenciate.\n");
				//changing directory
				if(chdir("/home/prajap6i/chapter5/GC2")!=0){//checks if directory successfully changed
					printf("Error in changing directory.\n");
					exit(1); //error exit
				}
				else{ //if change directory successfull
					char *args[2]={"pwd",NULL}; //specifying the whole command
					execvp("pwd",args); //executing the command
				}
			}
			else if(gc2>0){
				//for c2 we have
				int status;
				printf("C2 waiting for GC2.\n");
				int wait_res=waitpid(gc2,&status,0); //waiting for child 2
				printf("C2 resumed now working here.\n");
				printf("return value of waitpid= %d\n",&wait_res); //printing return value

				printf("Exit status of GC2: ");
				if(WIFEXITED(status)){ //normal exit
					printf("Normal exit.\n");
				}
				else if(WIFSIGNALED(status)){ //signaled exit
					printf("Signalled exit.\n");
				}
				else if(WIFSTOPPED(status)){ // stopped
					printf("Stopped by signal.\n");
				}
				else{ //abnormal exit
					printf("Abnormal exit.\n");
				}
			}
			else{
				printf("Fork failed,exitting program.\n");
				exit(1); //error exit, not fork exit
			}
		}
		else if(c2>0){
			int status;
			waitpid(c1,&status,0); //waiting for c1
			waitpid(c2,&status,0); //waiting for c2
			exit(0); //exitting the parent process
		}
		else{
			printf("Fork failed,exitting program.\n");
			exit(1); //error exit, not fork exit
		}
	}
	else{
		printf("Fork failed,exitting program.\n");
		exit(1); //error exit, not fork exit
	}
	return 0;
}
