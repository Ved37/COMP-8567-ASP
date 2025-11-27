#include<stdio.h>
#include<stdlib.h>
#include<unistd.h>
#include<fcntl.h>
#include<string.h>

int main(){
	umask(000);
	printf("Umask set successfull\n");
	//creating file lab3.txt
	int fd=open("lab3.txt",O_CREAT|O_RDWR,0666);
	if(fd==-1){//checking if file opeaned
		printf("Error in opeaning file\n");
	}
	else{
		printf("File Created successfully\n");
	}

	//writing into it
	char *new_line="Welcome to COMP 8567, University of Windsor"; 
	int sz=write(fd,new_line,strlen(new_line));
	if(fd==-1){//checking if file written
		printf("Error in writing data in file\n");
	}
	else{
		printf("Data written Successfully\n");
	}
	
	//copy text from file to buffer
	char *buff1;
	int loc=lseek(fd,23,SEEK_SET);//so that it reads from the start 
	int read_sz=read(fd,buff1,42);
	printf("%d\n",read_sz);

	//write more at the end
	char *new_line1="School of Computer Science,";
	loc=lseek(fd,22,SEEK_SET);
	int wr_sz=write(fd,new_line1,strlen(new_line1));
	if(wr_sz==-1){//checking if new line is written
		printf("Error in writing data in file\n");
	}
	else{
		printf("Data written Successfully\n");
	}

	//adding buffer to end
	char *buff2="University of Windsor";
	loc=lseek(fd,0,SEEK_END);
	int new_wr=write(fd,buff2,strlen(buff2));
	if(new_wr==-1){//checking if new bufer is written
		printf("Error in writing data in file\n");
	}
	else{
		printf("Data added from buffer written Successfully\n");
	}

	//inserting a hyphen
	loc=lseek(fd,15,SEEK_SET);
	char *hyp="-";
	int add_wr=write(fd,hyp,1); //adding hyphen as single character
	if(add_wr==-1){//checking if new bufer is written
		printf("Error in adding hyphen in file\n");
	}
	else{
		printf("hyphen added Successfully\n");
	}

	//move 12 position after the end
	loc=lseek(fd,0,SEEK_END); //getting at the end
	loc=lseek(fd,12,SEEK_CUR);	//getting 12 bytes more
	printf("location 12 after the end of file:%d\n",loc);

	//Replacing all characters with null
	loc=lseek(fd,-12,SEEK_END);
	char *space_buff="            ";//adding 12 spaces
	int sp_wr=write(fd,space_buff,12);
	if(sp_wr==-1){//checking if new bufer is written
		printf("Error in adding spaces in file\n");
	}
	else{
		printf("spaces added Successfully\n");
	}

	//closing the file descriptor
	close(fd);
}
