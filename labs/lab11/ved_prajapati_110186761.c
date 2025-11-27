#define _GNU_SOURCE //for the pthread_getattr_np to work here
#include<stdio.h>
#include<stdlib.h>
#include<pthread.h>
#include<unistd.h>

//Gloabal variables num1 and num2
int num1=300;
int num2=500;
//mutex variable
pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER;

//decrement function for thread
void *decrement(void* args){
	pthread_t thread_id=pthread_self(); //getting thread id
	int detach_state; //gettting the detach state
	pthread_attr_t attribute; //getting the attribute
	//getting threadid with the attribute
	pthread_getattr_np(thread_id,&attribute);
	//getting the state of the detached thread
	pthread_attr_getdetachstate(&attribute,&detach_state);

	//locking mutex
	pthread_mutex_lock(&mutex);
	//creating a detached state
	if(detach_state==PTHREAD_CREATE_DETACHED){
		num1=num1-10; //decrementing for only detached state
		printf("%u is the thread id in detached state\n",(unsigned int)thread_id); //to convert negative values to positive because thread id may give negative int
	}
	else{
		num2=num2-20; //decrementing for joinable state
		printf("%u is the thread id in joinable state\n",(unsigned int)thread_id); //to convert negative values to positive because thread id may give negative int
	}
	//unlocking mutex
	pthread_mutex_unlock(&mutex);
	//cleaning up
	pthread_attr_destroy(&attribute);
}


int main(){
	pthread_t thread[12]; //for 12 threads we need array of 10
	pthread_attr_t join,detach; //variables for detach and join
	int i;

	printf("Initial value of num1: %d\n",num1);
	printf("Initial value of num2: %d\n",num2);
	printf("-----------------------------\n"); //just to make it look good in the output screen
	//initiating thread attributes one for join and other for detach
	pthread_attr_init(&join);
	pthread_attr_init(&detach);
	//setting the detach for each attribute
	pthread_attr_setdetachstate(&join,PTHREAD_CREATE_JOINABLE);
	pthread_attr_setdetachstate(&detach,PTHREAD_CREATE_DETACHED);

	for(i=0;i<12;i++){
		if(i%2==0){ //even numbers for 6 threads to join
			if(pthread_create(&thread[i],&join,decrement,NULL)!=0){ //creating 6 threads with join
				fprintf(stderr,"Error in creating thread, Exiting the program\n");
				exit(1);
			}
		}
		else{ //odd numbers for 6 threads to detach
			if(pthread_create(&thread[i],&detach,decrement,NULL)!=0){ //creating 6 threads with detach
				fprintf(stderr,"Error in creating thread, Exiting the program\n");
				exit(1);
			}
		}
	}
	//main only waits for threads creating in joinable state
	for(i=0;i<12;i+=2){ //looping with even numbers to join only 6 of them
		if(pthread_join(thread[i],NULL)!=0){ //joining thread
			fprintf(stderr,"Unable to join thread.\n");
		}
	}
	sleep(1);//before destorying attribute delaying just to process everything and nothing is left behind
	//destroying attributes
	pthread_attr_destroy(&join);
	pthread_attr_destroy(&detach);
	//destorying mutex
	pthread_mutex_destroy(&mutex);
	//printing final values of num1 and num2
	printf("-----------------------------\n"); //just to make it look good in the output screen
	printf("Final value of num1: %d\n",num1);
	printf("Final value of num2: %d\n",num2);
}
