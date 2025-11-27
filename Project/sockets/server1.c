#include <netinet/in.h> //structure for storing address information
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h> //for socket APIs
#include <sys/types.h>
#include <string.h> 
#include <time.h> 
  
int main(int argc, char *argv[]){//E.g., 1, server
char *myTime;
time_t currentUnixTime; // time.h
int sd, client, portNumber;
socklen_t len;
struct sockaddr_in servAdd;

if(argc != 2){
fprintf(stderr,"Call model: %s <Port#>\n",argv[0]);
exit(0);
}
//socket()
if((sd = socket(AF_INET, SOCK_STREAM, 0))<0){
fprintf(stderr, "Could not create socket\n");
exit(1);
}

servAdd.sin_family = AF_INET;
servAdd.sin_addr.s_addr = htonl(INADDR_ANY);
sscanf(argv[1], "%d", &portNumber);
servAdd.sin_port = htons((uint16_t)portNumber);

//bind
bind(sd, (struct sockaddr *) &servAdd,sizeof(servAdd));
//listen
listen(sd, 5);

client=accept(sd,(struct sockaddr*)NULL,NULL);//accept()

//

char buff[255];
printf("\nType your message to the client\n");
fgets(buff, 255, stdin);
write(sd,buff,strlen(buff)+1);
/*
scanf("%s",&buff);
write(client, buff, 50);
*/
printf("Message from the client\n");
char buff1[255];
read(client, buff1, 255); 
printf("%s",buff1);

close(client);

}
