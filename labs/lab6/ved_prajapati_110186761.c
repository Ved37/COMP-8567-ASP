#include<stdio.h> //standard c input output
#include<stdlib.h> //standard c library functions
#include<signal.h> //for signal function
#include<unistd.h> //for alarm

int ctrlc_press=0; //global variable to check if ctrl +c is pressed or not

//sigint handler
void handle_ctrlc(int sig){
	if(!ctrlc_press){ //i.e if we get a ctrl c we start a timer
		ctrlc_press=1; //setting flag as 1 to get in the 5 sec mode
		alarm(5); //setting timer of 5 sec
	}
	else{ //otherwise we get a success of ctrl c and we simply exit
		printf("\nSuccess, exit code\n");
		exit(1); //exit program
	}
}

//for alarm handler
void handle_alm(int sig){
	ctrlc_press=0; //reset the flag if alarm is finished
	printf("You missed, press ctrl+c again and within 5 seconds another ctrl+c to stop\n");
}

int main(){
	//signal to handle conditions
	signal(SIGINT,handle_ctrlc); //sigint signal
	signal(SIGALRM,handle_alm); //alarm signal
	while(1){ //An infinite loop to keep program running
		printf("Entering CTR-C only once will not work, you need to enter it twice within a 5 second interval.\n");
		sleep(1); //loop runs every second
	}
}
