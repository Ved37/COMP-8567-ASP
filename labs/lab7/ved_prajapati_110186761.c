#include<stdio.h>
#include<stdlib.h>
#include<unistd.h>
#include<signal.h>
#include<string.h>
void print_mech(char *name,int pid,int ppid){ //printing mechanism that prints each time the name and its pid and ppid
	printf("This is from %s and this is my pid=%d and ppid=%d.\n",name,pid,ppid);
}

int main(){
	int c1,c2,gc,gcc;
	c1=fork(); //first fork that creates c1
	if(c1<0){printf("Error creating child1\n");exit(1);} //if c1 errors
	else if(c1==0){//execution of c1 process here
		gc=fork(); //create gc whose parent is c1
		if(gc<0){printf("Error creating grand child\n");exit(1);}
		else if(gc==0){
			gcc=fork(); //create gc whose parent is c1
			if(gcc<0){printf("Error creating great grand child\n");exit(1);}
			else if(gcc==0){
				printf("Main, c1, c2, gc are stoppped here and gcc will sleep 5 seconds.\n");
				sleep(5); //great grand child sleeps for five seconds
				print_mech("gcc",getpid(),getppid());
				sleep(2);
				kill(getppid(),SIGCONT); //waking up gc for execution
				pause(); //pausing gcc
			}
			else{
				kill(getpid(),SIGSTOP);//sending sigstop to gc
				//executing gc, after gcc wakes gc here
				print_mech("gc",getpid(),getppid()); //printing for gc
				sleep(2);
				kill(getppid(),SIGCONT); //waking up c1 for execution
				pause(); //pausing gc
			}
		}
		else{
			kill(getpid(),SIGSTOP);//sending sigstop to c1
			//exexuting c1, after gc wakes c1 here
			print_mech("c1",getpid(),getppid());
			sleep(2);
			//cannot continue main here,need to go to main to execute c2
			//waking up c2
			kill(getpid()+1,SIGCONT); //waking up c2 from here
			pause(); //pausing c1
		}
	}
	else{ //parent processs i.e main
		c2=fork();
		if(c2<0){printf("Error creating child2\n");exit(1);}
		else if(c2==0){ //this is the child2 process
			kill(getpid(),SIGSTOP); //sending sigstop to c2
			//executing c2, after c1 has done printing itself
			print_mech("c2",getpid(),getppid()); //printing for c2
			sleep(2);
			kill(getppid(),SIGCONT); //waking up main for execution
			pause(); //pausing c2
		}
		kill(getpid(),SIGSTOP); //main stops itself
		print_mech("main",getpid(),getppid()); //printing for main
		sleep(2);
		pause(); //pausing main
		kill(getpid(),SIGKILL); //sending kill to main to kill everything
	}
}
