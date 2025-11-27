#include <stdio.h>
#include <stdlib.h>
#include <string.h> //for string manupulation
#include <dirent.h> //defines some datatypes
#include <unistd.h> //symbolic constants and types
#include <ctype.h> //functions for testing and mapping characters
#include <stdbool.h> //boolean types and values
#include <signal.h> //for using signals

#define MAX_PROCS 32768 //max id of proccess that can happen, just for safety

typedef struct{
	int pid;  //process id
	int ppid;	//its parent process id
}Process;

Process processes[MAX_PROCS]; //global array to store all info
int proc_count=0; //counter for number of process loaded

// Get the parent PID (PPID) of a process
int get_ppid(int pid) {
    	char path[64]; // buffer to store the path of the file
    	FILE *fp; //file buffer
    	int ppid = -1; //if it fails then already initialized with -1

	sprintf(path, "/proc/%d/status", pid); //preparing the path
    	fp = fopen(path, "r"); //open file path
    	if (!fp) return -1; //error check if file cannot be opeaned

    	char line[256]; //buffer to store each line of the file
    	while (fgets(line, sizeof(line), fp)) { // read the file line by line
        	if (strncmp(line, "PPid:", 5) == 0) { //looking for line starting with PPid
            		sscanf(line + 5, "%d", &ppid); //extract the ppid value
            		break; //exit loop once ppid is found
        	}
    	}
    	fclose(fp); //close the file
    	return ppid; //return the extracted ppid
}

typedef enum{ //to define a number to each of the option so that switch can get it
        NONE,DASH_KGP,DASH_KPP,DASH_KSP,DASH_KPS,DASH_KGC,DASH_KCP,DASH_KIP,
	DASH_DCN,DASH_DND,DASH_PID,DASH_PSP,DASH_PGC,DASH_DKI,DASH_DST,
	DASH_DCT,DASH_KRP,DASH_MMD,DASH_MPD,DASH_UNKNOWN
}OptChoice;

//function to map string to num coz switch won't take any numbers
OptChoice get_opt_choice(const char *opt_str){
	    if(opt_str==NULL){return NONE;}
	    if (strcmp(opt_str, "-kgp") == 0) return DASH_KGP;
	    if (strcmp(opt_str, "-kpp") == 0) return DASH_KPP;
	    if (strcmp(opt_str, "-ksp") == 0) return DASH_KSP;
	    if (strcmp(opt_str, "-kps") == 0) return DASH_KPS;
	    if (strcmp(opt_str, "-kgc") == 0) return DASH_KGC;
	    if (strcmp(opt_str, "-kcp") == 0) return DASH_KCP;
	    if (strcmp(opt_str, "-kip") == 0) return DASH_KIP;
	    if (strcmp(opt_str, "-dcn") == 0) return DASH_DCN;
	    if (strcmp(opt_str, "-dnd") == 0) return DASH_DND;
	    if (strcmp(opt_str, "-pid") == 0) return DASH_PID;
	    if (strcmp(opt_str, "-psp") == 0) return DASH_PSP;
	    if (strcmp(opt_str, "-pgc") == 0) return DASH_PGC;
	    if (strcmp(opt_str, "-dki") == 0) return DASH_DKI;
	    if (strcmp(opt_str, "-dst") == 0) return DASH_DST;
	    if (strcmp(opt_str, "-dct") == 0) return DASH_DCT;
	    if (strcmp(opt_str, "-krp") == 0) return DASH_KRP;
	    if (strcmp(opt_str, "-mmd") == 0) return DASH_MMD;
	    if (strcmp(opt_str, "-mpd") == 0) return DASH_MPD;
	return DASH_UNKNOWN;
}

//function to load all running processes into memory once only
void load_processes(){
	DIR *dir=opendir("/proc"); //open the proc directory
	struct dirent *entry; //directory entry structure

	proc_count=0; //reset global process counter
	while((entry=readdir(dir))!=NULL && proc_count<MAX_PROCS){//reading each dir entry
		if(!isdigit(entry->d_name[0])) continue; //skipping non numberic entries

		int pid=atoi(entry->d_name); //convert dir name to pid
		int ppid=get_ppid(pid); //get parent pid
		if(ppid!=-1){	//if correct or successful
			processes[proc_count].pid=pid;
			processes[proc_count].ppid=ppid; //storing values each time
			proc_count++; //incrementing process count
		}
	}
	closedir(dir); //close directory
}
//check if the target pid exists
bool pid_exists(int pid) {
    for (int i = 0; i < proc_count; i++) { //loop through all pids and check if the target entered is there
        if (processes[i].pid == pid) return true;
    }
    return false;
}

//function to check if target is in the subtree rooted at root
bool is_descendant(int root, int target) {
	int current = target; //starting the walk from target process
    	while (current > 1) {
	        if (current == root) return true;
	        current = get_ppid(current);
	        if (current == -1) return false;  // Invalid process (missing /proc entry)
    	}
    	return root == target; //if the root and target are same then return true
}
//function is_descendant for the Vmrss and cpu time
bool is_descendant_for_mem(int root, int target) {
	if(root==target) return false; //not considering target itself
	int current = target; //starting the walk from target process
    	while (current > 1) {
	        if (current == root) return true;
	        current = get_ppid(current);
	        if (current == -1) return false;  // Invalid process (missing /proc entry)
    	}
    	return false; //if the root and target are same then return true
}

//safe kill process
bool safe_kill(int pid,int root){
	if (pid == 1 || pid == getppid()) {     // Check if process is protected
		printf("Protected process(BASH or init) %d not terminated\n", pid);  // Print protection message
		return false;                           // Return false indicating kill was blocked
	}

	if (kill(pid, SIGKILL) == 0) {             // Send SIGKILL signal to process
		printf("%d\n", pid);                   // Print PID of successfully killed process
		return true;                            // Return true indicating successful kill
	} else {
		perror("Kill failed");                  // Print error message if kill failed
		return false;                           // Return false indicating kill failed
	}
}
// Check if a process is currently stopped
bool is_stopped(int pid) {
	char path[64];
	FILE *fp;
	char state;

	snprintf(path, sizeof(path), "/proc/%d/status", pid); //get the status
	fp = fopen(path, "r"); //open the file path
	if (!fp) return false;

	char line[256];
	while (fgets(line, sizeof(line), fp)) {
	if (strncmp(line, "State:", 6) == 0) {
	    sscanf(line, "State:\t%c", &state); // Get process state code
	    break;
	}
	}
	fclose(fp);

	return state == 'T'; // 'T' means Stopped
}

//kill process according to relationship matching
void kill_processes(int target_pid, int root, const char *desc, bool(*match_func)(int,int,int)){ //function pointer for relationship matching
	bool found = false;                         // Flag to track if any processes were found
	printf("SIGKILL sent to %s of %d:\n", desc, target_pid);   // Print operation header

	for (int i = 0; i < proc_count; i++) {     // Iterate through all loaded processes
		if (match_func(processes[i].pid, processes[i].ppid, target_pid)) {  // Check if process matches relationship
			if (safe_kill(processes[i].pid, root)) {   // Attempt to kill matching process
				found = true;                   // Mark that we found at least one process
			}
		}
	}

	if (!found) printf("No %s found to kill.\n", desc);    // Print message if no processes found
}

//functions to match relationships of processes
bool match_child(int pid, int ppid, int target) {
    return ppid == target && pid != target;    // Parent is target, but not target itself
}

// Function to check if a process is a sibling of target
bool match_sibling(int pid, int ppid, int target) {
    int target_ppid = get_ppid(target);        // Get target's parent PID first
    if (target_ppid == -1) return false;       // Return false if target has no parent
    return ppid == target_ppid && pid != target;  // Same parent as target, but not target itself
}

// Function to check if a process is a sibling of target's parent
bool match_parent_sibling(int pid, int ppid, int target) {
    int target_ppid = get_ppid(target);        // Get target's parent PID
    if (target_ppid == -1) return false;       // Return false if target has no parent
    int target_gpid = get_ppid(target_ppid);   // Get target's grandparent PID
    if (target_gpid == -1) return false;       // Return false if target has no grandparent
    return ppid == target_gpid && pid != target_ppid && pid != target;    // Same grandparent, not parent or target
}

// Function to check if a process is a grandchild of target
bool match_grandchild(int pid, int ppid, int target) {
    // Check if ppid is a child of target by searching process list
    for (int i = 0; i < proc_count; i++) {     // Iterate through all processes
        if (processes[i].pid == ppid && processes[i].ppid == target) {  // If ppid's parent is target
            return true;                        // This process is a grandchild
        }
    }
    return false;                               // Not a grandchild
}

//KILL: functions to implement all arguments so that it does not cluter main function
//kill grandprent
void kill_gp(int root,int pid){
	int ppid = get_ppid(pid); //get the parent of the target
	int gpid = get_ppid(ppid); //get the parent again and it will be the grandparetn

    	if (gpid == -1) { //if fails to get the grandparent
        	printf("Unable to retrieve grandparent of process %d\n", pid);
	    	return; //stop execution
    	}
    	printf("Grandparent process killing:"); //operation description
	safe_kill(gpid,root); //attempt to kill
}
//kill parent
void kill_p(int root,int pid){
	int ppid=get_ppid(pid); //get the parent id only
	if (ppid == -1) {
	printf("Unable to retrieve parent of process %d\n", pid);
	return; //stop execution
	}
	printf("Parent process killing:");
	safe_kill(ppid,root);
}
//kill all children
void kill_c(int target){
	kill_processes(target,target,"children",match_child); //defined above function
}
//kill all sibling process
void kill_sp(int target){
	kill_processes(target,target,"siblings",match_sibling);
}
//kill all sibling of parent process
void kill_ps(int target) {
    	kill_processes(target,target,"parent siblings",match_parent_sibling);
}
//kill all grandchildren of process id
void kill_gc(int target) {
    	kill_processes(target,target,"grandchildren",match_grandchild);
}
//kill process id if there is a path from root to that process id
void kill_ip(int root, int target) {
	if (!is_descendant(root, target)) {        // Check if target is descendant of root
		printf("Process %d not in subtree of %d\n", target, root); // Print error if not descendant
		return;                                 // Exit function
	}
	printf("Killing procedure started for process: ");       // Print operation description
	safe_kill(target, root);                   // Attempt to kill target with safety checks
}
//counting processes
//count number of descendants, also will be used for -bop and -bcp
int count_des(int pid) {
    int count = 0;
    for (int i = 0; i < proc_count; i++) {
        if (processes[i].ppid == pid) {
            count++; // direct child
            count += count_des(processes[i].pid); // recursive for grandchildren and beyond
        }
    }
    return count;
}
// Count non-direct descendants
int count_ndes(int pid) {
    int count = 0;
    for (int i = 0; i < proc_count; i++) {
        if (processes[i].ppid == pid) {
            count += count_des(processes[i].pid); // count all descendants of child (i.e., skip child)
        }
    }
    return count;
}
//list matching pids
void list_pids(int target_pid, const char* label, bool (*match_func)(int, int, int)) {
    bool found = false; // Track if any matching processes were found
    printf("Listing %s of %d:\n", label, target_pid); // Print heading

    for (int i = 0; i < proc_count; i++) { //loop through all processes
        if (match_func(processes[i].pid, processes[i].ppid, target_pid)) { // Check relationship
            printf("%d\n", processes[i].pid); // Print matching PID
            found = true;
        }
    }

    if (!found) {
        printf("No %s found.\n", label); // Message if nothing matched
    }
}
//signal descendants either SIGKILL or SIGSTOP
int sig_des(int pid, int signal, int root) {
    int sent = 0;

    for (int i = 0; i < proc_count; i++) {
        if (processes[i].ppid == pid) {
            // First signal this child if safe
            if (processes[i].pid != root && processes[i].pid != getppid() && processes[i].pid != 1) {
                if (kill(processes[i].pid, signal) == 0) {
                    printf("%d\n", processes[i].pid);
                    sent++;
                } else {
                    perror("Signal failed");
                }
            }
            // Then recursively signal this child’s descendants
            sent += sig_des(processes[i].pid, signal, root);
        }
    }

    return sent;
}
//continue stopped processes
int continue_stopped_des(int pid, int root) {
    int continued = 0; //initial count for continued

    for (int i = 0; i < proc_count; i++) { //loop through the processes
        if (processes[i].ppid == pid) {
            // If process is stopped, send SIGCONT
            if (is_stopped(processes[i].pid)) { //if it is stopped
                if (kill(processes[i].pid, SIGCONT) == 0) { //sending signal to continue
                    printf("Continued: %d\n", processes[i].pid);
                    continued++;
                } else { //if failed
                    perror("Failed to continue");
                }
            }
            // Recurse further
            continued += continue_stopped_des(processes[i].pid, root);
        }
    }

    return continued;
}
//get VmRSS and CPU time
int get_vmrss(int pid) {
    char path[64], line[256];
    FILE *fp;
    int vmrss = -1; //initial for nothing captured

    snprintf(path, sizeof(path), "/proc/%d/status", pid);
    fp = fopen(path, "r"); //read the status file to get vmrss
    if (!fp) return -1;
    while (fgets(line, sizeof(line), fp)) {
        if (strncmp(line, "VmRSS:", 6) == 0) { //compare the 6th line which will be the vmrss
            sscanf(line + 6, "%d", &vmrss);
            break;
        }
    }
    fclose(fp);
    return vmrss;
}

// Retrieves the total CPU time used (in clock ticks) by a process
long get_cpu_ticks(int pid) {
	char path[64];
	FILE *fp;
	long utime, stime, cpu_ticks;
	snprintf(path, sizeof(path), "/proc/%d/stat", pid);
	fp = fopen(path, "r"); //read the stat file
	if (!fp) return -1;

	char dummy[512];
	// Skip first 13 fields
	for (int i = 0; i < 13; i++) fscanf(fp, "%s", dummy);
	// Read utime (14th) and stime (15th)
	fscanf(fp, "%ld %ld", &utime, &stime);
	fclose(fp);
	cpu_ticks=utime+stime; //only process time, not considering the child waiting and process time
	return cpu_ticks;
}
//mmd the VmRss function
void get_mmd(int target_pid){
	int max_mem = -1; //set main mem to -1 for error check
	for (int i = 0; i < proc_count; i++) { //loop through all processes
		if (is_descendant_for_mem(target_pid, processes[i].pid)) {
		    int mem = get_vmrss(processes[i].pid); //get the vmrss mem info
		    if (mem > max_mem) max_mem = mem; //seek the maximum one
		}
	}
	bool found = false; //for not found at the end
	for (int i = 0; i < proc_count; i++) { //loop through all process
		if (is_descendant_for_mem(target_pid, processes[i].pid)) {
		    int mem = get_vmrss(processes[i].pid); //get VmRSS again to check for any other that are similar
		    if (mem == max_mem) { //if we have the same then print
		        printf("%d is the descendant of %d consuming the most memory.\n", processes[i].pid, target_pid);
		        printf("VmRSS: %d bytes\n", max_mem * 1024); //multiply by 1024 to return bytes
		        found = true;
		    }
		}
	}
    	if (!found) printf("No descendants of %d found consuming memory.\n", target_pid); //not found appropriate message
}
//get mpd max cpu ticks for descendants of a process
void get_mpd(int target_pid){
	long max_cpu = -1; //set max_cpu -1 for error check
	for (int i = 0; i < proc_count; i++) {
		if (is_descendant_for_mem(target_pid, processes[i].pid)) {
		    long cpu = get_cpu_ticks(processes[i].pid); //get each cpu ticks
		    if (cpu > max_cpu) max_cpu = cpu; //store the maximum one
		}
	}
	bool found = false;
	for (int i = 0; i < proc_count; i++) { //loop through all processes
		if (is_descendant_for_mem(target_pid, processes[i].pid)) {
		    long cpu = get_cpu_ticks(processes[i].pid); //get the cpu time again to check any other that are similar
		    if (cpu == max_cpu) {
		        printf("%d is the descendant of %d that has used the most CPU time.\n", processes[i].pid, target_pid);
		        printf("Total CPU time: %ld clock ticks\n", max_cpu);
		        found = true;
		    }
		}
	}
	if (!found) printf("No descendants of %d found using CPU time.\n", target_pid); //not found appropriate message
}
//count all process for current bash
void count_bcp() {
	int bash_pid = getppid(); //get current bash pid
	int count = count_des(bash_pid); //start counting
	printf("%d\n", count); //print at the end
}
//count all process for every bash
void count_bop() {
	int count = 0;
	for (int i = 0; i < proc_count; i++) { //loop through all the processes
		char path[64], comm[64];
		snprintf(path, sizeof(path), "/proc/%d/comm", processes[i].pid); //see other bashes in comm file
		FILE *fp = fopen(path, "r");
		if (fp) {
		    if (fgets(comm, sizeof(comm), fp)) {
		        comm[strcspn(comm, "\n")] = 0;
		        if (strcmp(comm, "bash") == 0) { //if found bash
		            count += count_des(processes[i].pid); //count it's processes also
		        }
		    }
		    fclose(fp);
		}
	}
	printf("%d\n", count);
}
int main(int argc, char *argv[]) {
	//for the ones that have two arguments so that it does not go into the if statement with three arguments
	if (argc == 2 && strcmp(argv[1], "-bcp") == 0) {
        	load_processes(); //need to load process before to create the record otherwise answer will be zero
		count_bcp();
        	return 0;
    	}

    	if (argc == 2 && strcmp(argv[1], "-bop") == 0) {
        	load_processes();
		count_bop();
        	return 0;
    	}

    	if (argc < 3) { //show the usage info if happens to write the wrong command
        	fprintf(stderr, "Usage: %s [root_process] [process_id] [Option]\nCheck command again before running.\n", argv[0]);
        	return 1;
    	}

    	int root_pid = atoi(argv[1]); //extract the root pid
    	int target_pid = atoi(argv[2]); //extract the target pid
	OptChoice user_opt = get_opt_choice((argc == 4) ? argv[3] : NULL);

	//checks if the target is the descendent of root
    	if (!is_descendant(root_pid, target_pid)) {
        	printf("Process %d does not belong to the process subtree rooted at %d\n", target_pid, root_pid);
        	return 0;
    	}

	//show basic information
	printf("%d %d\n",target_pid,get_ppid(target_pid)); //print target and its parent

	// Load processes
	load_processes();
	//ensure that the target exists
	if (!pid_exists(target_pid)) {
    		printf("Check process %d not found in /proc. Exiting.\n", target_pid);
    		return 1;
	}

	//handling arguments using switch
	switch (user_opt) {
		//all kill processes
        	case DASH_KGP: kill_gp(root_pid,target_pid); break; //kill grandparent
		case DASH_KPP: kill_p(root_pid,target_pid); break; //kill parent
		case DASH_KCP: kill_c(target_pid); break; //kill all children
		case DASH_KSP: kill_sp(target_pid); break; //kill all siblings process
		case DASH_KPS: kill_ps(target_pid); break; //kill all sibling of parent process
		case DASH_KGC: kill_gc(target_pid); break; //kill all grandchildren of process
		case DASH_KIP: kill_ip(root_pid,target_pid); break; //kill process id with the root having path to that process
		//all count processes
		case DASH_DCN: //count number of descendants
			printf("Total descendants of %d: %d\n", target_pid, count_des(target_pid));
			break;
		case DASH_DND: //count number of non-direct descendants
			printf("Non-direct descendants of %d: %d\n", target_pid, count_ndes(target_pid));
			break;
		//listing of pids
		case DASH_PID: //list pid of all immediate descendants
			list_pids(target_pid, "children", match_child);
			break;
		case DASH_PSP: //list all pids of sibling of the given process id
			list_pids(target_pid, "siblings", match_sibling);
			break;
		case DASH_PGC: //list pids of all grandchilds of given process id
			list_pids(target_pid, "grandchildren", match_grandchild);
			break;
		//send signal to descendants
		case DASH_DKI: { //send sigkill to all the descendants
			printf("Sending SIGKILL to all descendants of %d:\n", target_pid);
			int count = sig_des(target_pid, SIGKILL, root_pid);
			if (count == 0) printf("No descendants to kill.\n");
			break;
		}
		case DASH_DCT: { //continue stopped processes
			printf("Sending SIGCONT to all stopped descendants of %d:\n", target_pid);
			int count = continue_stopped_des(target_pid, root_pid);
			if (count == 0) printf("No stopped descendants found to continue.\n");
			break;
		}
		case DASH_DST: { //send sigstop to all descendants
			printf("Sending SIGSTOP to all descendants of %d:\n", target_pid);
			int count = sig_des(target_pid, SIGSTOP, root_pid);
			if (count == 0) printf("No descendants to stop.\n");
			break;
		}
		//killing root process
		case DASH_KRP:{
			printf("Attempting to kill root process %d:\n", root_pid);
			if (!safe_kill(root_pid, root_pid)) {
				printf("Failed to kill root process %d (might be protected).\n", root_pid);
			}
            		break;
		}
		//get VmRSS info
		case DASH_MMD: {
			get_mmd(target_pid);
			break;
		}
		//get CPU ticks i.e CPU time
		case DASH_MPD: {
			get_mpd(target_pid);
			break;
		}
	        case NONE:
	            // No extra option, already handled above
	            break;
	        case DASH_UNKNOWN:
	        default:
	            fprintf(stderr, "Invalid or unsupported option: %s\n", argv[3]);
	            break;
    	}
    	return 0;
}
