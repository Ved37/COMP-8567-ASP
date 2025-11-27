#include<stdio.h>
#include<stdlib.h>
#include<unistd.h>
#include<pthread.h>
#include<signal.h>
//function for thread 1
void *f1(void *args){
	pthread_t thread1_id=pthread_self(); //own thread id
	pid_t process1_id,pid; //process id to which this thread is assigned and the forking id i.e child id
	process1_id=getpid();
	//the 10 second timer
	for(int i=0;i<10;i++){
		printf("This is thread %d from process %d\n",thread1_id,process1_id);
		sleep(1); //intervals of one second
	}
	//invoke a fork
	pid=fork();
	if(pid<0){printf("Error creating fork\n");exit(1);}
	else if(pid==0){
		//child area
		pthread_t child_thread=pthread_self();
		pid_t child_pid=getpid();
		while(1){
			printf("CHILD: This is thread %d from process %d\n",thread1_id,child_pid);
			sleep(1); //intervals of one second
		}
	}
	else{
		//parent area
		pid_t parent_id=getpid();
		pthread_t parent_thread=pthread_self();
		for(int i=0;i<30;i++){
			printf("PARENT: This is thread %d from process %d\n",parent_thread,parent_id);
			sleep(1); //intervals of one second
		}
		kill(pid,SIGKILL);
		printf("child killed\n");
	}
}
//function for second thread
void *f2(void *args){
	pthread_t thread2_id=pthread_self(); //own thread id
	pid_t process2_id=getpid(); //process id to which this thread is assigned
	while(1){
		printf("This is thread %d from process %d\n",thread2_id,process2_id);
		sleep(1); //intervals of one second
	}
}
int main(){
	pthread_t t1,t2; //thread variables
	//first thread
	pthread_create(&t1,NULL,f1,NULL);
	//second thread
	pthread_create(&t2,NULL,f2,NULL);
	//exit main thread
	pthread_exit(NULL);
	return 0;
}
