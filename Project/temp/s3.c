#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/wait.h>
#include <signal.h>
#include <errno.h>
#include <sys/stat.h>

#define PORT 8082
#define BUFFER_SIZE 4096
#define MAX_CLIENTS 10

// Function declarations
void handle_client(int client_fd);
void handle_store_file(int client_fd, char* command);
void handle_get_file(int client_fd, char* command);
void handle_delete_file(int client_fd, char* command);
void handle_create_tar(int client_fd, char* command);
void handle_list_files(int client_fd, char* command);
void create_directory_if_not_exists(const char* path);
void sigchld_handler(int s);

int main() {
    int server_fd, client_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    pid_t pid;
    
    // Set up signal handler for child processes
    struct sigaction sa;
    sa.sa_handler = sigchld_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    if (sigaction(SIGCHLD, &sa, NULL) == -1) {
        perror("sigaction");
        exit(1);
    }
    
    // Create socket
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == -1) {
        perror("Socket creation failed");
        exit(1);
    }
    
    // Set socket options
    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        perror("Setsockopt failed");
        exit(1);
    }
    
    // Configure server address
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);
    
    // Bind socket
    if (bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) == -1) {
        perror("Bind failed");
        exit(1);
    }
    
    // Listen for connections
    if (listen(server_fd, MAX_CLIENTS) == -1) {
        perror("Listen failed");
        exit(1);
    }
    
    // Create S3 directory if it doesn't exist
    create_directory_if_not_exists("S3");
    
    printf("S3 Server (TXT Storage) listening on port %d...\n", PORT);
    
    while (1) {
        // Accept client connection
        client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);
        if (client_fd == -1) {
            if (errno == EINTR) continue;
            perror("Accept failed");
            continue;
        }
        
        printf("S1 connected to S3\n");
        
        // Fork child process to handle S1's request
        pid = fork();
        if (pid == -1) {
            perror("Fork failed");
            close(client_fd);
            continue;
        } else if (pid == 0) {
            // Child process
            close(server_fd);
            handle_client(client_fd);
            close(client_fd);
            exit(0);
        } else {
            // Parent process
            close(client_fd);
        }
    }
    
    close(server_fd);
    return 0;
}

void handle_client(int client_fd) {
    char buffer[BUFFER_SIZE];
    int bytes_received;
    
    printf("S3 Child process %d handling S1 request\n", getpid());
    
    while (1) {
        memset(buffer, 0, BUFFER_SIZE);
        
        // Receive command from S1
        bytes_received = recv(client_fd, buffer, BUFFER_SIZE - 1, 0);
        if (bytes_received <= 0) {
            if (bytes_received == 0) {
                printf("S1 disconnected from S3\n");
            } else {
                perror("Receive failed");
            }
            break;
        }
        
        buffer[bytes_received] = '\0';
        printf("S3 received command: %s\n", buffer);
        
        // Parse and handle different commands from S1
        if (strncmp(buffer, "STORE", 5) == 0) {
            handle_store_file(client_fd, buffer);
        } else if (strncmp(buffer, "GET", 3) == 0) {
            handle_get_file(client_fd, buffer);
        } else if (strncmp(buffer, "DELETE", 6) == 0) {
            handle_delete_file(client_fd, buffer);
        } else if (strncmp(buffer, "TAR", 3) == 0) {
            handle_create_tar(client_fd, buffer);
        } else if (strncmp(buffer, "LIST", 4) == 0) {
            handle_list_files(client_fd, buffer);
        } else {
            char error_msg[] = "Unknown command\n";
            send(client_fd, error_msg, strlen(error_msg), 0);
        }
    }
}

void handle_store_file(int client_fd, char* command) {
    char filename[256];
    char dest_path[512];
    
    // Parse command: STORE filename destination_path
    if (sscanf(command, "STORE %s %s", filename, dest_path) != 2) {
        char error_msg[] = "Error: Invalid STORE command format\n";
        send(client_fd, error_msg, strlen(error_msg), 0);
        return;
    }
    
    // Convert ~S1 path to ~S3 path
    char local_dest_path[512];
    if (strncmp(dest_path, "~/S1", 4) == 0) {
        sprintf(local_dest_path, "S3%s", dest_path + 4);
    } else if (strncmp(dest_path, "~S1", 3) == 0) {
        sprintf(local_dest_path, "S3%s", dest_path + 3);
    } else {
        strcpy(local_dest_path, dest_path);
    }
    
    // Create directory if it doesn't exist
    char mkdir_command[600];
    sprintf(mkdir_command, "mkdir -p %s", local_dest_path);
    system(mkdir_command);
    
    // Send ready signal
    char ready_msg[] = "READY_FOR_FILE";
    send(client_fd, ready_msg, strlen(ready_msg), 0);
    
    // Receive file size
    long file_size;
    if (recv(client_fd, &file_size, sizeof(file_size), 0) <= 0) {
        printf("Failed to receive file size\n");
        return;
    }
    
    // Create full file path
    char file_path[600];
    sprintf(file_path, "%s/%s", local_dest_path, filename);
    
    // Open file for writing
    FILE* file = fopen(file_path, "wb");
    if (file == NULL) {
        printf("Failed to create file: %s\n", file_path);
        char error_msg[] = "Error: Cannot create file\n";
        send(client_fd, error_msg, strlen(error_msg), 0);
        return;
    }
    
    // Receive and write file data
    char buffer[BUFFER_SIZE];
    long bytes_received = 0;
    int chunk_size;
    
    while (bytes_received < file_size) {
        chunk_size = recv(client_fd, buffer, BUFFER_SIZE, 0);
        if (chunk_size <= 0) {
            printf("Error receiving file data\n");
            fclose(file);
            unlink(file_path);
            return;
        }
        
        fwrite(buffer, 1, chunk_size, file);
        bytes_received += chunk_size;
    }
    
    fclose(file);
    printf("S3 stored TXT file: %s (%ld bytes)\n", filename, file_size);
    
    char success_msg[] = "File stored successfully\n";
    send(client_fd, success_msg, strlen(success_msg), 0);
}

void handle_get_file(int client_fd, char* command) {
    // TODO: Implement TXT file retrieval
    char response[] = "Get TXT functionality not implemented yet\n";
    send(client_fd, response, strlen(response), 0);
}

void handle_delete_file(int client_fd, char* command) {
    // TODO: Implement TXT file deletion
    char response[] = "Delete TXT functionality not implemented yet\n";
    send(client_fd, response, strlen(response), 0);
}

void handle_create_tar(int client_fd, char* command) {
    // TODO: Implement tar creation for all TXT files
    char response[] = "Create TXT tar functionality not implemented yet\n";
    send(client_fd, response, strlen(response), 0);
}

void handle_list_files(int client_fd, char* command) {
    // TODO: Implement TXT file listing
    char response[] = "List TXT files functionality not implemented yet\n";
    send(client_fd, response, strlen(response), 0);
}

void create_directory_if_not_exists(const char* path) {
    struct stat st = {0};
    if (stat(path, &st) == -1) {
        if (mkdir(path, 0755) == -1) {
            perror("mkdir");
        } else {
            printf("Created directory: %s\n", path);
        }
    }
}

void sigchld_handler(int s) {
    while (waitpid(-1, NULL, WNOHANG) > 0);
}
