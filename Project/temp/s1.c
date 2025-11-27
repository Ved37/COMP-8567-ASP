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

#define PORT 8080
#define S2_PORT 8081
#define S3_PORT 8082
#define S4_PORT 8083
#define BUFFER_SIZE 4096
#define MAX_CLIENTS 10

// Function declarations
void prcclient(int client_fd);
void handle_uploadf(int client_fd, char* command);
void handle_downlf(int client_fd, char* command);
void handle_removef(int client_fd, char* command);
void handle_downltar(int client_fd, char* command);
void handle_dispfnames(int client_fd, char* command);
int connect_to_server(int port);
void create_directory_if_not_exists(const char* path);
void sigchld_handler(int s);
int receive_file_from_client(int client_fd, char* filename, char* dest_path);
int transfer_file_to_server(char* filename, char* local_path, char* dest_path, int server_port);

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
    
    // Create S1 directory if it doesn't exist
    create_directory_if_not_exists("S1");
    
    printf("S1 Server listening on port %d...\n", PORT);
    
    while (1) {
        // Accept client connection
        client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);
        if (client_fd == -1) {
            if (errno == EINTR) continue; // Interrupted by signal
            perror("Accept failed");
            continue;
        }
        
        printf("Client connected from %s:%d\n", 
               inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));
        
        // Fork child process to handle client
        pid = fork();
        if (pid == -1) {
            perror("Fork failed");
            close(client_fd);
            continue;
        } else if (pid == 0) {
            // Child process
            close(server_fd); // Child doesn't need server socket
            prcclient(client_fd);
            close(client_fd);
            exit(0);
        } else {
            // Parent process
            close(client_fd); // Parent doesn't need client socket
        }
    }
    
    close(server_fd);
    return 0;
}

void prcclient(int client_fd) {
    char buffer[BUFFER_SIZE];
    int bytes_received;
    
    printf("Child process %d handling client\n", getpid());
    
    while (1) {
        memset(buffer, 0, BUFFER_SIZE);
        
        // Receive command from client
        bytes_received = recv(client_fd, buffer, BUFFER_SIZE - 1, 0);
        if (bytes_received <= 0) {
            if (bytes_received == 0) {
                printf("Client disconnected\n");
            } else {
                perror("Receive failed");
            }
            break;
        }
        
        buffer[bytes_received] = '\0';
        printf("Received command: %s\n", buffer);
        
        // Parse and handle different commands
        if (strncmp(buffer, "uploadf", 7) == 0) {
            handle_uploadf(client_fd, buffer);
        } else if (strncmp(buffer, "downlf", 6) == 0) {
            handle_downlf(client_fd, buffer);
        } else if (strncmp(buffer, "removef", 7) == 0) {
            handle_removef(client_fd, buffer);
        } else if (strncmp(buffer, "downltar", 8) == 0) {
            handle_downltar(client_fd, buffer);
        } else if (strncmp(buffer, "dispfnames", 10) == 0) {
            handle_dispfnames(client_fd, buffer);
        } else {
            char error_msg[] = "Unknown command\n";
            send(client_fd, error_msg, strlen(error_msg), 0);
        }
    }
}

void handle_uploadf(int client_fd, char* command) {
    char* token;
    char* command_copy = strdup(command);
    char* filenames[3];
    char destination_path[256];
    int file_count = 0;
    char response[BUFFER_SIZE];
    
    // Parse command: uploadf filename1 [filename2] [filename3] destination_path
    token = strtok(command_copy, " ");
    token = strtok(NULL, " "); // Skip "uploadf"
    
    // Get filenames
    while (token != NULL && file_count < 3) {
        if (strncmp(token, "~S1", 3) == 0 || strncmp(token, "~/S1", 4) == 0) {
            // This is the destination path
            strcpy(destination_path, token);
            break;
        }
        filenames[file_count] = strdup(token);
        file_count++;
        token = strtok(NULL, " ");
    }
    
    if (file_count == 0) {
        sprintf(response, "Error: No files specified\n");
        send(client_fd, response, strlen(response), 0);
        free(command_copy);
        return;
    }
    
    // Convert ~S1 to S1 for local path
    char local_dest_path[512];
    if (strncmp(destination_path, "~/S1", 4) == 0) {
        sprintf(local_dest_path, "S1%s", destination_path + 4);
    } else if (strncmp(destination_path, "~S1", 3) == 0) {
        sprintf(local_dest_path, "S1%s", destination_path + 3);
    }
    
    // Create destination directory if it doesn't exist
    char mkdir_command[600];
    sprintf(mkdir_command, "mkdir -p %s", local_dest_path);
    system(mkdir_command);
    
    int upload_success = 0;
    
    // Process each file
    for (int i = 0; i < file_count; i++) {
        char* filename = filenames[i];
        
        // Receive file from client
        if (receive_file_from_client(client_fd, filename, local_dest_path)) {
            // Determine file type and handle accordingly
            char* extension = strrchr(filename, '.');
            if (extension != NULL) {
                if (strcmp(extension, ".c") == 0) {
                    // Keep .c files locally
                    printf("Stored .c file locally: %s/%s\n", local_dest_path, filename);
                } else if (strcmp(extension, ".pdf") == 0) {
                    // Transfer to S2
                    if (transfer_file_to_server(filename, local_dest_path, destination_path, S2_PORT)) {
                        // Delete from S1 after successful transfer
                        char file_path[512];
                        sprintf(file_path, "%s/%s", local_dest_path, filename);
                        unlink(file_path);
                        printf("Transferred .pdf file to S2: %s\n", filename);
                    }
                } else if (strcmp(extension, ".txt") == 0) {
                    // Transfer to S3
                    if (transfer_file_to_server(filename, local_dest_path, destination_path, S3_PORT)) {
                        // Delete from S1 after successful transfer
                        char file_path[512];
                        sprintf(file_path, "%s/%s", local_dest_path, filename);
                        unlink(file_path);
                        printf("Transferred .txt file to S3: %s\n", filename);
                    }
                } else if (strcmp(extension, ".zip") == 0) {
                    // Transfer to S4
                    if (transfer_file_to_server(filename, local_dest_path, destination_path, S4_PORT)) {
                        // Delete from S1 after successful transfer
                        char file_path[512];
                        sprintf(file_path, "%s/%s", local_dest_path, filename);
                        unlink(file_path);
                        printf("Transferred .zip file to S4: %s\n", filename);
                    }
                }
            }
            upload_success++;
        }
        free(filenames[i]);
    }
    
    sprintf(response, "Successfully uploaded %d out of %d files\n", upload_success, file_count);
    send(client_fd, response, strlen(response), 0);
    
    free(command_copy);
}

// Helper function to receive file from client
int receive_file_from_client(int client_fd, char* filename, char* dest_path) {
    char file_path[512];
    sprintf(file_path, "%s/%s", dest_path, filename);
    
    // Send ready signal to client
    char ready_msg[] = "READY_FOR_FILE";
    send(client_fd, ready_msg, strlen(ready_msg), 0);
    
    // Receive file size first
    long file_size;
    if (recv(client_fd, &file_size, sizeof(file_size), 0) <= 0) {
        printf("Failed to receive file size\n");
        return 0;
    }
    
    // Open file for writing
    FILE* file = fopen(file_path, "wb");
    if (file == NULL) {
        printf("Failed to create file: %s\n", file_path);
        return 0;
    }
    
    // Receive file data
    char buffer[BUFFER_SIZE];
    long bytes_received = 0;
    int chunk_size;
    
    while (bytes_received < file_size) {
        chunk_size = recv(client_fd, buffer, BUFFER_SIZE, 0);
        if (chunk_size <= 0) {
            printf("Error receiving file data\n");
            fclose(file);
            unlink(file_path);
            return 0;
        }
        
        fwrite(buffer, 1, chunk_size, file);
        bytes_received += chunk_size;
    }
    
    fclose(file);
    printf("Received file: %s (%ld bytes)\n", filename, file_size);
    return 1;
}

// Helper function to transfer file to storage servers (S2/S3/S4)
int transfer_file_to_server(char* filename, char* local_path, char* dest_path, int server_port) {
    int server_fd = connect_to_server(server_port);
    if (server_fd == -1) {
        printf("Failed to connect to storage server on port %d\n", server_port);
        return 0;
    }
    
    // Send STORE command
    char command[512];
    sprintf(command, "STORE %s %s", filename, dest_path);
    send(server_fd, command, strlen(command), 0);
    
    // Wait for ready signal
    char response[64];
    recv(server_fd, response, sizeof(response), 0);
    
    // Send file
    char file_path[512];
    sprintf(file_path, "%s/%s", local_path, filename);
    
    FILE* file = fopen(file_path, "rb");
    if (file == NULL) {
        printf("Failed to open file for transfer: %s\n", file_path);
        close(server_fd);
        return 0;
    }
    
    // Get file size
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    fseek(file, 0, SEEK_SET);
    
    // Send file size
    send(server_fd, &file_size, sizeof(file_size), 0);
    
    // Send file data
    char buffer[BUFFER_SIZE];
    size_t bytes_read;
    while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, file)) > 0) {
        send(server_fd, buffer, bytes_read, 0);
    }
    
    fclose(file);
    close(server_fd);
    
    return 1;
}

void handle_downlf(int client_fd, char* command) {
    // TODO: Implement file download functionality
    char response[] = "Download functionality not implemented yet\n";
    send(client_fd, response, strlen(response), 0);
}

void handle_removef(int client_fd, char* command) {
    // TODO: Implement file removal functionality
    char response[] = "Remove functionality not implemented yet\n";
    send(client_fd, response, strlen(response), 0);
}

void handle_downltar(int client_fd, char* command) {
    // TODO: Implement tar download functionality
    char response[] = "Tar download functionality not implemented yet\n";
    send(client_fd, response, strlen(response), 0);
}

void handle_dispfnames(int client_fd, char* command) {
    // TODO: Implement file listing functionality
    char response[] = "File listing functionality not implemented yet\n";
    send(client_fd, response, strlen(response), 0);
}

int connect_to_server(int port) {
    int sock_fd;
    struct sockaddr_in server_addr;
    
    if ((sock_fd = socket(AF_INET, SOCK_STREAM, 0)) == -1) {
        perror("Socket creation failed");
        return -1;
    }
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    
    if (connect(sock_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) == -1) {
        perror("Connection failed");
        close(sock_fd);
        return -1;
    }
    
    return sock_fd;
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
    // Wait for all dead child processes
    while (waitpid(-1, NULL, WNOHANG) > 0);
}
