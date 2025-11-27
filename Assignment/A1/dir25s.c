#define _XOPEN_SOURCE 500 //for ftw_phys to work, bcoz it tells to give access to posix features
#include<stdio.h> //for input,output and file handling
#include<stdlib.h> //general purpose liibrary for standard c
#include<ftw.h> //for the assignment, nftw usage
#include<string.h> //for string manipulation
#include<stdint.h> // it is for the intmax_h in the -sizef functionality
//header files requireed for copy functionality
#include<dirent.h> //contains constructs that helps in directory traversing
#include<errno.h> //macros for reporting and retreiving error conditions
#include<sys/types.h> //used to define data types used in system source code

#include<unistd.h> //for the use of rmdir(), miscllaneous symbolic constants and types
#include<libgen.h> //for the use of basename(), basically for pattern matching

#define MAX_FTW_DEPTH 16 //setting for nftw normal setting for depth

//global variables to track things
char *target_filename=NULL; //file name storage variable
char *target_dirname=NULL; //directory storage variable
char *target_ext=NULL; //extension storage variable
int match_found_flag=0; //for match attributes
int delete_match_found=0; //for delete specifically
size_t file_count=0; //sizet:unsigned int data type used to, represent size of object in bytes
size_t dir_count=0; //use for directory count
off_t total_size=0; //a signed int type used to represent file size

//-srch functionality
int search_callback(const char *fpath,const struct stat *sb,int typeflag,struct FTW *ftwbuff){
	if(typeflag==FTW_F){ //checks if it is a file uwinf the flags
		const char *name=strrchr(fpath,'/'); //returns pointer to last occurence of given thing
		if(name && strcmp(name+1,target_filename)==0){ //checks if the file path matches the target
			printf("%s\n",fpath);
			match_found_flag=1;
		}
	}
	return 0; //continue the program
}

//-listdir functionlity
int listdir_callback(const char *fpath, const struct stat *sb, int typeflag, struct FTW *ftwbuff){
	if(typeflag==FTW_D){ //here it checks for direcotories
		const char *name=strrchr(fpath,'/'); //extract the last string after the slash
		if(name && strcmp(name+1,target_dirname)==0){ //checks the extracted and given string
			printf("%s\n",fpath); //prints the path
			match_found_flag=1;
		}
	}
	return 0;
}

// -list functionality
int list_all_callback(const char *fpath, const struct stat *sb, int typeflag, struct FTW *ftwbuff){
	printf("%s\n",fpath); //simply list all the paths here
	return 0;
}

// -lext functionality
int lext_callback(const char *fpath, const struct stat *sb, int typeflag, struct FTW *ftwbuff){
	if(typeflag==FTW_F){ //checks if it is a file uwinf the flags
		const char *dot=strrchr(fpath,'.'); //returns pointer to last occurence of given thing
		if(dot && strcmp(dot,target_ext)==0){ //checks if the file path matches the target
			printf("%s\n",fpath);
			match_found_flag=1;
		}
	}
	return 0;
}

// -countf functionality
int countf_callback(const char *fpath, const struct stat *sb, int typeflag, struct FTW *ftwbuff){
	if(typeflag==FTW_F){ //gets only files
		printf("%s\n",fpath); //prints their paths
		file_count++; //increment the count
	}
	return 0;
}

// -countd functionality
int countd_callback(const char *fpath, const struct stat *sb, int typeflag, struct FTW *ftwbuff){
	if(typeflag==FTW_D){ //gets only directories
		printf("%s\n",fpath); //simply print the path 
		dir_count++; //increment the directory count
	}
	return 0;
}

// -sizef functionality
int sizef_callback(const char *fpath, const struct stat *sb, int typeflag, struct FTW *ftwbuff){
	if(typeflag==FTW_F){ //get files only
		total_size += sb->st_size; //sb is the struct that contains file metadata, st_size is size of file
	}
	return 0;
}

// -cp functionality
int copy_dir(const char *src, const char *dest){
	DIR *dir=opendir(src); //this opens dir, pointer to dir stram, opendir returns null on failure if dir does not exist
	if(!dir){ //failing to show if the dir does not exist
		perror("opendir"); //prints the error of not being able to open a directory
		return -1; //exits program
	}
	//create destiation dir
	mkdir(dest,0755); //rwe for owner and re for group and others
	struct dirent *entry; //represents the structure dirent and there is entry in it
	while((entry=readdir(dir)) != NULL){ //reads each entry one by one
		//skip . and ..  cur dir and parent dir
		if(strcmp(entry->d_name,".")==0 || strcmp(entry->d_name,"..")==0){continue;}

		char src_path[4096], dest_path[4096];
		snprintf(src_path, sizeof(src_path), "%s/%s", src, entry->d_name); //builds the full path 
		snprintf(dest_path, sizeof(dest_path), "%s/%s", dest, entry->d_name); //builds the full path

		struct stat st; //get the metadata like size, type, permission etc
		if(stat(src_path, &st)==-1){ //if getting error in stat
			perror("stat");
			continue;
		}

		if(S_ISDIR(st.st_mode)){ //if its directory then call function again 
			//recursive copy for sub directories
			copy_dir(src_path,dest_path);
		}
		else if(S_ISREG(st.st_mode)){ //if its a file then copy contents into new one
			//copy files content
			FILE *src_f=fopen(src_path,"rb"); //open source file to read in binary mode
			FILE *dest_f=fopen(dest_path,"wb"); //open dest file to write in binary mode
			if(!src_f || !dest_f){ //display error if either fails to open and clode to prevent any leaks
				perror("fopen");
				if(src_f){fclose(src_f);}
				if(dest_f){fclose(dest_f);}
				continue;
			}
			char buffer[8192]; //buffer 
			size_t n;
			//copy contents in chunks read buffer amount and writes in dest
			//this avoids memory overload;
			while((n=fread(buffer,1,sizeof(buffer),src_f))>0){ 
				fwrite(buffer,1,n,dest_f); 
			}
			//close both files after copying
			fclose(src_f);
			fclose(dest_f);
		}
	}
	//lode directory stram
	closedir(dir);
	return 0;
}

// for the -mv functionality we already have copy, but we need the delete
int delete_dir(const char *path){
	DIR *dir=opendir(path); //this opens dir, pointer to dir stram, opendir returns null on failure if dir does not exist
	if(!dir){ //failing to show if the dir does not exist
		perror("opendir");
		return -1;
	}
	//create destiation dir

	struct dirent *entry; //represents the structure dirent and there is entry in it
	while((entry=readdir(dir)) != NULL){ //reads each entry one by one
		//skip . and ..  cur dir and parent dir
		if(strcmp(entry->d_name,".")==0 || strcmp(entry->d_name,"..")==0){continue;}

		char full_path[4096];
		snprintf(full_path, sizeof(full_path), "%s/%s", path, entry->d_name); //builds the full path 

		struct stat st; //get the metadata like size, type, permission etc
		if(stat(full_path, &st)==-1){ //if getting error in stat
			perror("stat");
			continue;
		}

		if(S_ISDIR(st.st_mode)){ //if its directory then call function again 
			//recursive copy for sub directories
			delete_dir(full_path);
		}
		else{
			if(remove(full_path)!=0){
				perror("remove");
			}
		}
	}
	//lode directory stram
	closedir(dir);

	//delete the now-empty directory itself
	if(rmdir(path)!=0){
		perror("rmdir");
		return -1;
	}
	return 0;
}

//-dlt functionality
int delete_ext_callback(const char *fpath, const struct stat *sb, int typeflag, struct FTW *ftwbuff){
	if(typeflag==FTW_F){ //gets only files
		const char *dot=strrchr(fpath,'.'); //seperates string after dot
		if(dot && strcmp(dot,target_ext)==0){ //checks similarity of extractede and given extension
			if(remove(fpath)==0){ //if removing successfull
				printf("Deleted: %s\n",fpath); //print the removed file path
				delete_match_found=1; //update the flag
			}
			else{
				perror(fpath); //print error of path 
			}
		}
	}
	return 0;
}

//main function
int main(int argc, char *argv[]){ //here argc means how many arguments and argv means the collection of all arguments
	//checks if the command and argument passed are proper
	if(argc<2){
		printf("Error in the command, please check!\n");
		return 1; //exits the program
	}

	int path_op; //stores if the functions runs perfectly of shows error


	if(strcmp(argv[1],"-srch")==0 && argc==4){ //search functionality
		target_filename=argv[2]; //get the filename to check from the argument
		const char *root_dir=argv[3]; //takes the third argument as input in the variable
		match_found_flag=0; //set flag to zero initally
		path_op=nftw(root_dir, search_callback, MAX_FTW_DEPTH, FTW_PHYS);

		if(path_op==-1){ //error in running nftw
			printf("Error in searching. Please check command.\n");
			return 1; //ends the program
		}

		if(!match_found_flag){ //if there is no match
			printf("No file found named:%s\n",target_filename);
			return 1; //ends the program
		}
	}
	else if(strcmp(argv[1],"-listdir")==0 && argc==4){
		target_dirname=argv[2]; //get the target directory name from user
		const char *root_dir=argv[3]; //get the directory name from user
		match_found_flag=0; //set flag to zero initially
		path_op=nftw(root_dir, listdir_callback, MAX_FTW_DEPTH, FTW_PHYS);
		if(path_op==-1){ //error in running nftw
			printf("Error in getting directories. Please check command.\n");
			return 1; //ends the program
		}
		if(!match_found_flag){ //if the direcotry doesn't exist
			printf("No such directory named: %s\n",target_dirname);
			return 1; //exits the program
		}
	}
	else if(strcmp(argv[1],"-list")==0 && argc==3){ //listing all directories
		const char *root_dir=argv[2]; //get the name of directory by user
		path_op=nftw(root_dir, list_all_callback, MAX_FTW_DEPTH, FTW_PHYS);
		if(path_op==-1){ //error in runnign nftw
			printf("Wrong file path, please check.\n");
			return 1; //exits the program
		}
	}
	else if(strcmp(argv[1],"-lext")==0 && argc==4){
		target_ext=argv[3]; //get the extension from the user
		const char *root_dir=argv[2]; //get direcory form the user
		match_found_flag=0; //set the flag to zero initially
		path_op=nftw(root_dir, lext_callback, MAX_FTW_DEPTH, FTW_PHYS);
		if(path_op==-1){//error in running nftw
			printf("Error in getting files. Please check command.\n");
			return 1; //exit the program
		}
		if(!match_found_flag){ //getting no files with extension
			printf("No files found with extension: %s\n",target_ext);
			return 1; //exit the program
		}
	}
	else if(strcmp(argv[1],"-countf")==0 && argc==3){
		file_count=0; //set initial file count to zero
		const char *root_dir=argv[2]; //get directory from uesr
		path_op=nftw(root_dir, countf_callback, MAX_FTW_DEPTH, FTW_PHYS);
		if(path_op==-1){ //error in running nftw
			printf("Error in counting files. Please check command.\n");
			return 1; //exits program
		}
		printf("%zu files under %s.\n",file_count, root_dir); //%zu to print value of sizet
	}
	else if(strcmp(argv[1],"-countd")==0 && argc==3){
		dir_count=0; //set initial count to zero
		const char *root_dir=argv[2]; //get the directory from useer
		path_op=nftw(root_dir, countd_callback, MAX_FTW_DEPTH, FTW_PHYS);
		if(path_op==-1){
			printf("Error in counting directory. Please check command.\n");
			return 1;
		}
		printf("%zu directories under %s.\n",dir_count, root_dir); //%zu to print value of sizet
	}
	else if(strcmp(argv[1],"-sizef")==0 && argc==3){
		total_size=0;
		const char *root_dir=argv[2]; //get the directory fromt the user
		path_op=nftw(root_dir, sizef_callback, MAX_FTW_DEPTH, FTW_PHYS);
		if(path_op==-1){ //if nftw does'nt work then error
			printf("Error in getting size. Please check command.\n");
			return 1; //exits program
		}
		printf("%jd total bytes of files under %s.\n", (intmax_t)total_size, root_dir); 
		//intmax_t is largest guaranteed integer value, including huge file sizes
		//means it can hold any value
		//%js hold for intmax_t --- off_t can be anything, so you can't hope to work it in any system(32bit, 64bit, something platform dependent)
	}
	else if(strcmp(argv[1],"-cp")==0 && argc==4){
		//extract path from command line
		const char *src=argv[2]; //source path
		const char *dest_root=argv[3]; //destination path

		//extract final folder name from source to append to dest
		const char *src_folder_name=strrchr(src,'/'); //make a copy to get it modified
		if(!src_folder_name) src_folder_name=src; //getting file name if no slash
		else src_folder_name++; //if slash then ignore the slash

		//builds the final dest=dest_roor/src_folder_name
		char final_dest[4096]; //because it the the default block size, lowest amount a file will consume
		snprintf(final_dest, sizeof(final_dest), "%s/%s", dest_root,src_folder_name);

		//calling the copy directory func and handling error if any
		if(copy_dir(src, final_dest)==0){
			printf("copied %s to %s \n",src,final_dest);
		}
		else{
			fprintf(stderr,"Failed to copy %s\n",src);
		}
	}
	else if(strcmp(argv[1],"-mv")==0 && argc==4){ //for moving( first copy then delete
		//extract path from command line
		const char *src=argv[2]; //source path pointer
		const char *dest_root=argv[3]; //destination path poiter

		//extract final folder name from source to append to dest
		const char *src_copy=strdup(argv[2]); //create a copy to safely handle src
		char *base_name=basename(src_copy); //gets the last name i.e after /

		//builds the final dest=dest_roor/src_folder_name
		char final_dest[4096]; //because it the the default block size, lowest amount a file will consume
		snprintf(final_dest, sizeof(final_dest), "%s/%s", dest_root,base_name);

		//calling the copy directory func and handling error if any
		if(copy_dir(src,final_dest)==0){ //first check if its copied then move on to delete
			if(delete_dir(src)==0){
				printf("moved %s to %s \n",src,final_dest); //successfully moved
			}
			else{
				fprintf(stderr,"Failed to delete, but copied successfully.%s\n",src); //print if copied but failed to delete
			}
		}
		else{
			fprintf(stderr,"Failed to move %s\n",src); //print if failed to move
		}
		free(src_copy); //the copy we made need to be freed to handle effectively
	}
	else if(strcmp(argv[1],"-dlt")==0 && argc==4){
		target_ext=argv[3]; //get the extension from user to delete
		delete_match_found=0; //set initial flag to zero
		const char *root_dir=argv[2]; //get the directory name from the user
		path_op=nftw(root_dir, delete_ext_callback, MAX_FTW_DEPTH, FTW_PHYS);
		if(path_op==-1){ //error in running nftw
			printf("Error in deleteing file. Please check command!:\n");
			return 1; //exits the program
		}
		if(!delete_match_found){ //theres no match found
			printf("No files found with extension %s under %s.\n",target_ext,root_dir);
			return 1; //exits the program
		}
	}
	return 0;
}
