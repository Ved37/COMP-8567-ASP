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
#include <dirent.h>

#define PORT 9031 // Define port for server S1
#define S2_PORT 9032 // Define port for server S2
#define S3_PORT 9033 // Define port for server S3
#define S4_PORT 9034 // Define port for server S4
#define BUFFER_SIZE 4096 // Define buffer size for data transfer
#define MAX_CLIENTS 10 // Define maximum number of clients

// Function declarations
void prcclient(int client_fd); // Process client requests
void handle_uploadf(int client_fd, char* command); // Handle file upload command
void handle_downlf(int client_fd, char* command); // Handle file download command
void handle_removef(int client_fd, char* command); // Handle file removal command
void handle_downltar(int client_fd, char* command); // Handle tar file download command
void handle_dispfnames(int client_fd, char* command); // Handle display filenames command
int connect_to_server(int port); // Connect to a storage server
void create_directory_if_not_exists(const char* path); // Create directory if it doesn't exist
void sigchld_handler(int s); // Handle SIGCHLD signal
int receive_file_from_client(int client_fd, char* full_file_path); // Receive file from client
int transfer_file_to_server(char* local_file_path, char* filename, char* dest_path, int server_port); // Transfer file to storage server
void send_file_from_local(int client_fd, char* filepath, char* filename); // Send file from local storage
void get_file_from_server(int client_fd, char* filepath, char* filename, int server_port); // Get file from storage server
int delete_file_from_server(char* filepath, int server_port); // Delete file from storage server
char* get_tar_from_server(int server_port, char* filetype); // Get tar file from storage server
char* get_file_list_from_server(char* pathname, int server_port); // Get file list from storage server

int main() {
    int server_fd, client_fd; // Declare server and client file descriptors
    struct sockaddr_in server_addr, client_addr; // Declare server and client address structures
    socklen_t client_len = sizeof(client_addr); // Initialize client address length
    pid_t pid; // Declare process ID for forking
    
    // Set up signal handler for child processes
    struct sigaction sa; // Declare signal action structure
    sa.sa_handler = sigchld_handler; // Set handler function
    sigemptyset(&sa.sa_mask); // Clear signal mask
    sa.sa_flags = SA_RESTART; // Set signal flags to restart interrupted system calls
    if (sigaction(SIGCHLD, &sa, NULL) == -1) { // Register SIGCHLD handler
        perror("sigaction"); // Print error if sigaction fails
        exit(1); // Exit on failure
    }
    
    // Create socket
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == -1) { // Create TCP socket
        perror("Socket creation failed"); // Print error if socket creation fails
        exit(1); // Exit on failure
    }
    
    // Set socket options
    int opt = 1; // Option value for socket reuse
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) { // Allow address reuse
        perror("Setsockopt failed"); // Print error if setsockopt fails
        exit(1); // Exit on failure
    }
    
    // Configure server address
    memset(&server_addr, 0, sizeof(server_addr)); // Clear server address structure
    server_addr.sin_family = AF_INET; // Set address family to IPv4
    server_addr.sin_addr.s_addr = INADDR_ANY; // Bind to any available address
    server_addr.sin_port = htons(PORT); // Set port number (convert to network byte order)
    
    // Bind socket
    if (bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) == -1) { // Bind socket to address
        perror("Bind failed"); // Print error if bind fails
        exit(1); // Exit on failure
    }
    
    // Listen for connections
    if (listen(server_fd, MAX_CLIENTS) == -1) { // Listen for incoming connections
        perror("Listen failed"); // Print error if listen fails
        exit(1); // Exit on failure
    }
    
    // Create S1 directory if it doesn't exist
    const char *home = getenv("HOME"); // Get home directory path
    char dir_path[1024]; // Buffer for directory path
    snprintf(dir_path, sizeof(dir_path), "%s/S1", home); // Construct S1 directory path
    create_directory_if_not_exists(dir_path); // Create S1 directory if needed
    
    printf("S1 Server listening on port %d...\n", PORT); // Print server startup message
    
    while (1) { // Infinite loop to accept clients
        // Accept client connection
        client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &client_len); // Accept client connection
        if (client_fd == -1) { // Check for accept error
            if (errno == EINTR) continue; // Continue if interrupted by signal
            perror("Accept failed"); // Print error if accept fails
            continue; // Continue to next iteration
        }
        
        printf("Client connected from %s:%d\n", 
               inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port)); // Print client connection details
        
        // Fork child process to handle client
        pid = fork(); // Create child process
        if (pid == -1) { // Check for fork error
            perror("Fork failed"); // Print error if fork fails
            close(client_fd); // Close client socket
            continue; // Continue to next iteration
        } else if (pid == 0) { // Child process
            close(server_fd); // Close server socket in child
            prcclient(client_fd); // Process client requests
            close(client_fd); // Close client socket
            exit(0); // Exit child process
        } else { // Parent process
            close(client_fd); // Close client socket in parent
        }
    }
    
    close(server_fd); // Close server socket (unreachable due to infinite loop)
    return 0; // Return success (unreachable)
}

void prcclient(int client_fd) { // Process client requests
    char buffer[BUFFER_SIZE]; // Buffer for receiving commands
    int bytes_received; // Store number of bytes received
    
    printf("Child process %d handling client\n", getpid()); // Print child process ID
    
    while (1) { // Infinite loop to handle client commands
        memset(buffer, 0, BUFFER_SIZE); // Clear buffer
        
        // Receive command from client
        bytes_received = recv(client_fd, buffer, BUFFER_SIZE - 1, 0); // Receive data from client
        if (bytes_received <= 0) { // Check if client disconnected or error occurred
            if (bytes_received == 0) { // Client disconnected
                printf("Client disconnected\n"); // Print disconnection message
            } else { // Error occurred
                perror("Receive failed"); // Print error
            }
            break; // Exit loop
        }
        
        buffer[bytes_received] = '\0'; // Null-terminate received data
        printf("Received command: %s\n", buffer); // Print received command
        
        // Parse and handle different commands
        if (strncmp(buffer, "uploadf", 7) == 0) { // Check for uploadf command
            handle_uploadf(client_fd, buffer); // Handle upload command
        } else if (strncmp(buffer, "downlf", 6) == 0) { // Check for downlf command
            handle_downlf(client_fd, buffer); // Handle download command
        } else if (strncmp(buffer, "removef", 7) == 0) { // Check for removef command
            handle_removef(client_fd, buffer); // Handle remove command
        } else if (strncmp(buffer, "downltar", 8) == 0) { // Check for downltar command
            handle_downltar(client_fd, buffer); // Handle tar download command
        } else if (strncmp(buffer, "dispfnames", 10) == 0) { // Check for dispfnames command
            handle_dispfnames(client_fd, buffer); // Handle display filenames command
        } else { // Unknown command
            char error_msg[] = "Unknown command\n"; // Prepare error message
            send(client_fd, error_msg, strlen(error_msg), 0); // Send error to client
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
    token = strtok(NULL, " ");
    
    // Get filenames
    while (token != NULL && file_count < 3) {
        if (strncmp(token, "~S1", 3) == 0 || strncmp(token, "~/S1", 4) == 0) {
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
    
    // Convert ~S1 to S1 for local path (used only for .c files)
    char local_dest_path[512];
    if (strncmp(destination_path, "~/S1", 4) == 0) {
        const char *home = getenv("HOME");
        sprintf(local_dest_path, "%s/S1%s", home, destination_path + 4);
    } else if (strncmp(destination_path, "~S1", 3) == 0) {
        const char *home = getenv("HOME");
        sprintf(local_dest_path, "%s/S1%s", home, destination_path + 3);
    }
    
    int upload_success = 0;
    
    // Process each file
    for (int i = 0; i < file_count; i++) {
        char* filename = filenames[i];
        
        // Create unique temp file path
        char temp_file_path[512];
        sprintf(temp_file_path, "/tmp/s1_upload_%d_%s", getpid(), filename);
        
        // Receive file into temp path
        if (receive_file_from_client(client_fd, temp_file_path)) {
            // Determine file type and handle accordingly
            char* extension = strrchr(filename, '.');
            if (extension != NULL) {
                if (strcmp(extension, ".c") == 0) {
                    // Create directory in S1 for .c files
                    char mkdir_command[600];
                    sprintf(mkdir_command, "mkdir -p %s", local_dest_path);
                    system(mkdir_command);
                    
                    // Move temp file to final path in S1
                    char final_path[512];
                    sprintf(final_path, "%s/%s", local_dest_path, filename);
                    if (rename(temp_file_path, final_path) == 0) {
                        printf("Stored .c file locally: %s\n", final_path);
                        upload_success++;
                    } else {
                        perror("Failed to move .c file");
                        unlink(temp_file_path);
                    }
                } else if (strcmp(extension, ".pdf") == 0) {
                    if (transfer_file_to_server(temp_file_path, filename, destination_path, S2_PORT)) {
                        unlink(temp_file_path);
                        printf("Transferred .pdf file to S2: %s\n", filename);
                        upload_success++;
                    } else {
                        unlink(temp_file_path);
                    }
                } else if (strcmp(extension, ".txt") == 0) {
                    if (transfer_file_to_server(temp_file_path, filename, destination_path, S3_PORT)) {
                        unlink(temp_file_path);
                        printf("Transferred .txt file to S3: %s\n", filename);
                        upload_success++;
                    } else {
                        unlink(temp_file_path);
                    }
                } else if (strcmp(extension, ".zip") == 0) {
                    if (transfer_file_to_server(temp_file_path, filename, destination_path, S4_PORT)) {
                        unlink(temp_file_path);
                        printf("Transferred .zip file to S4: %s\n", filename);
                        upload_success++;
                    } else {
                        unlink(temp_file_path);
                    }
                }
            } else {
                unlink(temp_file_path);
            }
        }
        free(filenames[i]);
    }
    
    sprintf(response, "Successfully uploaded %d out of %d files\n", upload_success, file_count);
    send(client_fd, response, strlen(response), 0);
    
    free(command_copy);
}

int receive_file_from_client(int client_fd, char* full_file_path) {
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
    FILE* file = fopen(full_file_path, "wb");
    if (file == NULL) {
        printf("Failed to create file: %s\n", full_file_path);
        return 0;
    }
    
    // Receive file data
    char buffer[BUFFER_SIZE];
    long bytes_received = 0;
    int chunk_size;
    
    while (bytes_received < file_size) {
        chunk_size = recv(client_fd, buffer, BUFFER_SIZE, 0);
        if (chunk_size <= 0) break;
        
        fwrite(buffer, 1, chunk_size, file);
        bytes_received += chunk_size;
    }
    
    fclose(file);
    if (bytes_received != file_size) {
        printf("Incomplete file receive: %ld/%ld bytes\n", bytes_received, file_size);
        unlink(full_file_path);
        return 0;
    }
    
    return 1;
}

int transfer_file_to_server(char* local_file_path, char* filename, char* dest_path, int server_port) {
    int server_fd = connect_to_server(server_port);
    if (server_fd == -1) {
        return 0;
    }
    
    // Send STORE command
    char command[1024];
    sprintf(command, "STORE %s %s", filename, dest_path);
    send(server_fd, command, strlen(command), 0);
    
    // Wait for ready signal
    char response[64];
    recv(server_fd, response, sizeof(response), 0);
    
    if (strncmp(response, "READY_FOR_FILE", 14) != 0) {
        printf("Storage server not ready\n");
        close(server_fd);
        return 0;
    }
    
    // Open local file
    FILE* file = fopen(local_file_path, "rb");
    if (file == NULL) {
        printf("Cannot open local file: %s\n", local_file_path);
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
        if (send(server_fd, buffer, bytes_read, 0) == -1) {
            printf("Error sending file data to storage\n");
            fclose(file);
            close(server_fd);
            return 0;
        }
    }
    
    fclose(file);
    
    // Receive success response
    memset(response, 0, sizeof(response));
    recv(server_fd, response, sizeof(response), 0);
    
    close(server_fd);
    
    return (strncmp(response, "File stored successfully", 24) == 0);
}

void handle_downlf(int client_fd, char* command) { // Handle file download command
    char* token; // Token for parsing command
    char* command_copy = strdup(command); // Copy command for tokenization
    char* filenames[2]; // Array for up to 2 filenames
    int file_count = 0; // Count of files to download
    
    // Parse command: downlf filename1 [filename2]
    token = strtok(command_copy, " "); // Skip command name
    token = strtok(NULL, " "); // Get first filename
    
    while (token != NULL && file_count < 2) { // Loop until no more tokens or max files
        filenames[file_count] = strdup(token); // Store filename
        file_count++; // Increment file count
        token = strtok(NULL, " "); // Get next token
    }
    
    if (file_count == 0) { // Check if no files specified
        char error_msg[] = "Error: No files specified\n"; // Prepare error message
        send(client_fd, error_msg, strlen(error_msg), 0); // Send error to client
        free(command_copy); // Free command copy
        return; // Exit function
    }
    
    // Send file count to client
    send(client_fd, &file_count, sizeof(file_count), 0); // Send number of files
    
    // Process each file
    for (int i = 0; i < file_count; i++) { // Loop through files
        char* filepath = filenames[i]; // Get current filepath
        char* filename = strrchr(filepath, '/'); // Extract filename from path
        if (filename) filename++; else filename = filepath; // Handle case with no path
        
        // Determine file type and get from appropriate server
        char* extension = strrchr(filename, '.'); // Get file extension
        if (extension != NULL) { // Check if extension exists
            if (strcmp(extension, ".c") == 0) { // Check for .c file
                send_file_from_local(client_fd, filepath, filename); // Send from local storage
            } else if (strcmp(extension, ".pdf") == 0) { // Check for .pdf file
                get_file_from_server(client_fd, filepath, filename, S2_PORT); // Get from S2
            } else if (strcmp(extension, ".txt") == 0) { // Check for .txt file
                get_file_from_server(client_fd, filepath, filename, S3_PORT); // Get from S3
            } else if (strcmp(extension, ".zip") == 0) { // Check for .zip file
                get_file_from_server(client_fd, filepath, filename, S4_PORT); // Get from S4
            }
        }
        free(filenames[i]); // Free filename memory
    }
    
    free(command_copy); // Free command copy
}

void send_file_from_local(int client_fd, char* filepath, char* filename) { // Send file from local storage
    char local_path[512]; // Buffer for local path
    const char *home = getenv("HOME"); // Get home directory
    if (strncmp(filepath, "~/S1", 4) == 0) { // Check for ~/S1 prefix
        sprintf(local_path, "%s/S1%s", home, filepath + 4); // Construct local path
    } else if (strncmp(filepath, "~S1", 3) == 0) { // Check for ~S1 prefix
        sprintf(local_path, "%s/S1%s", home, filepath + 3); // Construct local path
    }
    
    FILE* file = fopen(local_path, "rb"); // Open file in binary read mode
    if (file == NULL) { // Check if file opening failed
        // Send error signal
        long error_size = -1; // Error size indicator
        send(client_fd, filename, strlen(filename) + 1, 0); // Send filename
        send(client_fd, &error_size, sizeof(error_size), 0); // Send error size
        return; // Exit function
    }
    
    // Send filename
    send(client_fd, filename, strlen(filename) + 1, 0); // Send filename to client
    
    // Get and send file size
    fseek(file, 0, SEEK_END); // Move to end of file
    long file_size = ftell(file); // Get file size
    fseek(file, 0, SEEK_SET); // Move back to start
    send(client_fd, &file_size, sizeof(file_size), 0); // Send file size
    
    // Send file data
    char buffer[BUFFER_SIZE]; // Buffer for file data
    size_t bytes_read; // Bytes read in each iteration
    while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, file)) > 0) { // Read and send file chunks
        send(client_fd, buffer, bytes_read, 0); // Send chunk to client
    }
    
    fclose(file); // Close file
    printf("Sent local file: %s\n", filename); // Log success
}

void get_file_from_server(int client_fd, char* filepath, char* filename, int server_port) {
    int server_fd = connect_to_server(server_port);
    if (server_fd == -1) {
        printf("Failed to connect to storage server on port %d\n", server_port);
        send(client_fd, filename, strlen(filename) + 1, 0);
        long error_size = -1;
        send(client_fd, &error_size, sizeof(error_size), 0);
        return;
    }

    // Send GET command
    char command[512];
    sprintf(command, "GET %s", filepath);
    if (send(server_fd, command, strlen(command), 0) == -1) {
        printf("Failed to send GET command to port %d\n", server_port);
        send(client_fd, filename, strlen(filename) + 1, 0);
        long error_size = -1;
        send(client_fd, &error_size, sizeof(error_size), 0);
        close(server_fd);
        return;
    }

    // Receive filename from storage
    char recv_filename[256];
    int bytes_recvd = recv(server_fd, recv_filename, sizeof(recv_filename) - 1, 0);
    if (bytes_recvd <= 0) {
        printf("Failed to receive filename from storage on port %d\n", server_port);
        send(client_fd, filename, strlen(filename) + 1, 0);
        long error_size = -1;
        send(client_fd, &error_size, sizeof(error_size), 0);
        close(server_fd);
        return;
    }
    recv_filename[bytes_recvd] = '\0';

    // Receive file size
    long file_size;
    if (recv(server_fd, &file_size, sizeof(file_size), 0) != sizeof(file_size)) {
        printf("Failed to receive file size from storage on port %d\n", server_port);
        send(client_fd, filename, strlen(filename) + 1, 0);
        long error_size = -1;
        send(client_fd, &error_size, sizeof(error_size), 0);
        close(server_fd);
        return;
    }

    // Forward to client
    if (send(client_fd, filename, strlen(filename) + 1, 0) == -1 ||
        send(client_fd, &file_size, sizeof(file_size), 0) == -1) {
        printf("Failed to send filename or size to client\n");
        close(server_fd);
        return;
    }

    if (file_size <= 0) {
        close(server_fd);
        return;
    }

    // Forward data
    char buffer[BUFFER_SIZE];
    long bytes_received = 0;
    int chunk_size;
    while (bytes_received < file_size) {
        chunk_size = recv(server_fd, buffer, BUFFER_SIZE, 0);
        if (chunk_size <= 0) {
            printf("Error receiving data from storage on port %d\n", server_port);
            break;
        }
        if (send(client_fd, buffer, chunk_size, 0) != chunk_size) {
            printf("Error forwarding data to client\n");
            break;
        }
        bytes_received += chunk_size;
    }

    if (bytes_received != file_size) {
        printf("Incomplete data transfer from storage: %ld/%ld bytes\n", bytes_received, file_size);
    }

    close(server_fd);
}

void handle_removef(int client_fd, char* command) { // Handle file removal command
    char* token; // Token for parsing command
    char* command_copy = strdup(command); // Copy command for tokenization
    char* filenames[2]; // Array for up to 2 filenames
    int file_count = 0; // Count of files to delete
    int success_count = 0; // Count of successfully deleted files
    char response[BUFFER_SIZE]; // Buffer for response message
    
    // Parse command: removef filename1 [filename2]
    token = strtok(command_copy, " "); // Skip command name
    token = strtok(NULL, " "); // Get first filename
    
    while (token != NULL && file_count < 2) { // Loop until no more tokens or max files
        filenames[file_count] = strdup(token); // Store filename
        file_count++; // Increment file count
        token = strtok(NULL, " "); // Get next token
    }
    
    if (file_count == 0) { // Check if no files specified
        sprintf(response, "Error: No files specified\n"); // Prepare error message
        send(client_fd, response, strlen(response), 0); // Send error to client
        free(command_copy); // Free command copy
        return; // Exit function
    }
    
    // Process each file for deletion
    for (int i = 0; i < file_count; i++) { // Loop through files
        char* filepath = filenames[i]; // Get current filepath
        char* filename = strrchr(filepath, '/'); // Extract filename
        if (filename) filename++; else filename = filepath; // Handle case with no path
        
        // Determine file type and delete from appropriate server
        char* extension = strrchr(filename, '.'); // Get file extension
        if (extension != NULL) { // Check if extension exists
            if (strcmp(extension, ".c") == 0) { // Check for .c file
                // Delete from local S1
                char local_path[512]; // Buffer for local path
                const char *home = getenv("HOME"); // Get home directory
                if (strncmp(filepath, "~/S1", 4) == 0) { // Check for ~/S1 prefix
                    sprintf(local_path, "%s/S1%s", home, filepath + 4); // Construct local path
                } else if (strncmp(filepath, "~S1", 3) == 0) { // Check for ~S1 prefix
                    sprintf(local_path, "%s/S1%s", home, filepath + 3); // Construct local path
                }
                
                if (unlink(local_path) == 0) { // Attempt to delete file
                    printf("Deleted local .c file: %s\n", filename); // Log success
                    success_count++; // Increment success counter
                } else { // Deletion failed
                    printf("Failed to delete local file: %s\n", filename); // Log error
                }
            } else if (strcmp(extension, ".pdf") == 0) { // Check for .pdf file
                // Delete from S2
                if (delete_file_from_server(filepath, S2_PORT)) { // Attempt deletion from S2
                    printf("Deleted .pdf file from S2: %s\n", filename); // Log success
                    success_count++; // Increment success counter
                }
            } else if (strcmp(extension, ".txt") == 0) { // Check for .txt file
                // Delete from S3
                if (delete_file_from_server(filepath, S3_PORT)) { // Attempt deletion from S3
                    printf("Deleted .txt file from S3: %s\n", filename); // Log success
                    success_count++; // Increment success counter
                }
            } else if (strcmp(extension, ".zip") == 0) { // Check for .zip file
                // Delete from S4
                if (delete_file_from_server(filepath, S4_PORT)) { // Attempt deletion from S4
                    printf("Deleted .zip file from S4: %s\n", filename); // Log success
                    success_count++; // Increment success counter
                }
            }
        }
        free(filenames[i]); // Free filename memory
    }
    
    sprintf(response, "Successfully deleted %d out of %d files\n", success_count, file_count); // Prepare response
    send(client_fd, response, strlen(response), 0); // Send response to client
    
    free(command_copy); // Free command copy
}

int delete_file_from_server(char* filepath, int server_port) { // Delete file from storage server
    int server_fd = connect_to_server(server_port); // Connect to storage server
    if (server_fd == -1) { // Check for connection failure
        printf("Failed to connect to storage server on port %d\n", server_port); // Log error
        return 0; // Return failure
    }
    
    // Send DELETE command
    char command[512]; // Buffer for command
    sprintf(command, "DELETE %s", filepath); // Construct DELETE command
    send(server_fd, command, strlen(command), 0); // Send command to server
    
    // Receive response
    char response[256]; // Buffer for server response
    recv(server_fd, response, sizeof(response), 0); // Receive response
    
    close(server_fd); // Close server socket
    
    return (strstr(response, "success") != NULL); // Return success if response contains "success"
}

void handle_downltar(int client_fd, char* command) {
    char* token;
    char* command_copy = strdup(command);
    char filetype[16];
    
    // Parse command: downltar filetype
    token = strtok(command_copy, " ");
    token = strtok(NULL, " ");
    
    if (token == NULL) {
        char error_msg[] = "Error: No file type specified\n";
        send(client_fd, error_msg, strlen(error_msg), 0);
        free(command_copy);
        return;
    }
    
    strcpy(filetype, token);
    
    if (strcmp(filetype, ".c") == 0) {
        // Create tar of all .c files in S1
        const char *home = getenv("HOME");
        char tar_path[512];
        sprintf(tar_path, "%s/cfiles.tar", home);
        char tar_command[1024];
        sprintf(tar_command, "find %s/S1 -name '*.c' -exec tar -rf %s {} + 2>/dev/null", home, tar_path);
        
        system(tar_command);
        
        // Send tar file to client
        FILE* tar_file = fopen(tar_path, "rb");
        if (tar_file != NULL) {
            // Send filename
            char filename[] = "cfiles.tar";
            send(client_fd, filename, strlen(filename) + 1, 0);
            
            // Get and send file size
            fseek(tar_file, 0, SEEK_END);
            long file_size = ftell(tar_file);
            fseek(tar_file, 0, SEEK_SET);
            send(client_fd, &file_size, sizeof(file_size), 0);
            
            // Send file data
            char buffer[BUFFER_SIZE];
            size_t bytes_read;
            while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, tar_file)) > 0) {
                send(client_fd, buffer, bytes_read, 0);
            }
            
            fclose(tar_file);
            unlink(tar_path); // Clean up temp file
            printf("Sent cfiles.tar to client\n");
        } else {
            char error_msg[] = "Error creating tar file\n";
            send(client_fd, error_msg, strlen(error_msg), 0);
        }
    } else if (strcmp(filetype, ".pdf") == 0) {
        // Request tar from S2
        char* tar_data = get_tar_from_server(S2_PORT, "pdf");
        if (tar_data != NULL) {
            // Extract filename, file size, and data
            char* filename = tar_data;
            if (strstr(filename, ".tar") == NULL) {
                send(client_fd, filename, strlen(filename), 0);
                free(tar_data);
                return;
            }
            char* ptr = tar_data + strlen(filename) + 1;
            long file_size;
            memcpy(&file_size, ptr, sizeof(file_size));
            ptr += sizeof(file_size);
            
            // Send to client
            send(client_fd, filename, strlen(filename) + 1, 0);
            send(client_fd, &file_size, sizeof(file_size), 0);
            if (file_size > 0) {
                send(client_fd, ptr, file_size, 0);
            }
            free(tar_data);
            printf("Sent pdf.tar to client\n");
        } else {
            char error_msg[] = "Error getting PDF tar from S2\n";
            send(client_fd, error_msg, strlen(error_msg), 0);
        }
    } else if (strcmp(filetype, ".txt") == 0) {
        // Request tar from S3
        char* tar_data = get_tar_from_server(S3_PORT, "txt");
        if (tar_data != NULL) {
            // Extract filename, file size, and data
            char* filename = tar_data;
            if (strstr(filename, ".tar") == NULL) {
                send(client_fd, filename, strlen(filename), 0);
                free(tar_data);
                return;
            }
            char* ptr = tar_data + strlen(filename) + 1;
            long file_size;
            memcpy(&file_size, ptr, sizeof(file_size));
            ptr += sizeof(file_size);
            
            // Send to client
            send(client_fd, filename, strlen(filename) + 1, 0);
            send(client_fd, &file_size, sizeof(file_size), 0);
            if (file_size > 0) {
                send(client_fd, ptr, file_size, 0);
            }
            free(tar_data);
            printf("Sent text.tar to client\n");
        } else {
            char error_msg[] = "Error getting TXT tar from S3\n";
            send(client_fd, error_msg, strlen(error_msg), 0);
        }
    }
    
    free(command_copy);
}

char* get_tar_from_server(int server_port, char* filetype) {
    int server_fd = connect_to_server(server_port);
    if (server_fd == -1) {
        char* error_msg = strdup("Error: Cannot connect to storage server\n");
        return error_msg;
    }
    
    // Send TAR command
    char command[256];
    sprintf(command, "TAR %s", filetype);
    if (send(server_fd, command, strlen(command), 0) == -1) {
        close(server_fd);
        char* error_msg = strdup("Error: Failed to send TAR command\n");
        return error_msg;
    }
    
    // Receive filename
    char filename[256];
    int bytes_received = recv(server_fd, filename, sizeof(filename) - 1, 0);
    if (bytes_received <= 0) {
        close(server_fd);
        char* error_msg = strdup("Error: Failed to receive filename from storage\n");
        return error_msg;
    }
    filename[bytes_received] = '\0';
    
    // Check if it's an error message (not ending in .tar)
    if (strstr(filename, ".tar") == NULL) {
        close(server_fd);
        return strdup(filename); // Return error message
    }
    
    // Receive file size
    long file_size;
    if (recv(server_fd, &file_size, sizeof(file_size), 0) <= 0) {
        close(server_fd);
        char* error_msg = strdup("Error: Failed to receive file size from storage\n");
        return error_msg;
    }
    
    if (file_size <= 0) {
        close(server_fd);
        char* error_msg = strdup("Error: Invalid tar file size\n");
        return error_msg;
    }
    
    // Allocate buffer for filename and data
    char* tar_data = malloc(strlen(filename) + 1 + sizeof(file_size) + file_size);
    if (!tar_data) {
        close(server_fd);
        char* error_msg = strdup("Error: Memory allocation failed\n");
        return error_msg;
    }
    
    // Copy filename and file size to tar_data
    char* ptr = tar_data;
    strcpy(ptr, filename);
    ptr += strlen(filename) + 1;
    memcpy(ptr, &file_size, sizeof(file_size));
    ptr += sizeof(file_size);
    
    // Receive file data
    long bytes_received_total = 0;
    int chunk_size;
    while (bytes_received_total < file_size) {
        chunk_size = recv(server_fd, ptr, file_size - bytes_received_total, 0);
        if (chunk_size <= 0) {
            close(server_fd);
            free(tar_data);
            char* error_msg = strdup("Error: Failed to receive tar data\n");
            return error_msg;
        }
        ptr += chunk_size;
        bytes_received_total += chunk_size;
    }
    
    close(server_fd);
    return tar_data;
}

void handle_dispfnames(int client_fd, char* command) { // Handle display filenames command
    char* token; // Token for parsing command
    char* command_copy = strdup(command); // Copy command for tokenization
    char pathname[512]; // Buffer for pathname
    
    // Parse command: dispfnames pathname
    token = strtok(command_copy, " "); // Skip command name
    token = strtok(NULL, " "); // Get pathname
    
    if (token == NULL) { // Check if pathname is missing
        char error_msg[] = "Error: No pathname specified\n"; // Prepare error message
        send(client_fd, error_msg, strlen(error_msg), 0); // Send error to client
        free(command_copy); // Free command copy
        return; // Exit function
    }
    
    strcpy(pathname, token); // Store pathname
    
    // Convert pathname to local path
    char local_path[512]; // Buffer for local path
    const char *home = getenv("HOME"); // Get home directory
    if (strncmp(pathname, "~/S1", 4) == 0) { // Check for ~/S1 prefix
        sprintf(local_path, "%s/S1%s", home, pathname + 4); // Construct local path
    } else if (strncmp(pathname, "~S1", 3) == 0) { // Check for ~S1 prefix
        sprintf(local_path, "%s/S1%s", home, pathname + 3); // Construct local path
    }
    
    // Get list of .c files locally
    char c_files[2048] = ""; // Buffer for .c file list
    DIR *dir = opendir(local_path); // Open directory
    if (dir != NULL) { // Check if directory opened
        struct dirent *entry; // Directory entry
        while ((entry = readdir(dir)) != NULL) { // Read directory entries
            if (entry->d_type == DT_REG) { // Check for regular file
                char* ext = strrchr(entry->d_name, '.'); // Get file extension
                if (ext && strcmp(ext, ".c") == 0) { // Check for .c extension
                    if (strlen(c_files) > 0) strcat(c_files, "\n"); // Add newline if not first file
                    strcat(c_files, entry->d_name); // Append filename
                }
            }
        }
        closedir(dir); // Close directory
    }
    
    // Get file lists from other servers
    char* pdf_files = get_file_list_from_server(pathname, S2_PORT); // Get .pdf files from S2
    char* txt_files = get_file_list_from_server(pathname, S3_PORT); // Get .txt files from S3
    char* zip_files = get_file_list_from_server(pathname, S4_PORT); // Get .zip files from S4
    
    // Combine and send the list
    char combined_list[4096]; // Buffer for combined file list
    sprintf(combined_list, ".c files:\n%s\n.pdf files:\n%s\n.txt files:\n%s\n.zip files:\n%s\n",
            c_files, 
            pdf_files ? pdf_files : "None", // Include .pdf files or "None"
            txt_files ? txt_files : "None", // Include .txt files or "None"
            zip_files ? zip_files : "None"); // Include .zip files or "None"
    
    send(client_fd, combined_list, strlen(combined_list), 0); // Send combined list to client
    
    // Free allocated memory
    if (pdf_files) free(pdf_files); // Free .pdf file list
    if (txt_files) free(txt_files); // Free .txt file list
    if (zip_files) free(zip_files); // Free .zip file list
    
    free(command_copy); // Free command copy
}

char* get_file_list_from_server(char* pathname, int server_port) { // Get file list from storage server
    int server_fd = connect_to_server(server_port); // Connect to storage server
    if (server_fd == -1) { // Check for connection failure
        return NULL; // Return failure
    }
    
    // Send LIST command
    char command[512]; // Buffer for command
    sprintf(command, "LIST %s", pathname); // Construct LIST command
    send(server_fd, command, strlen(command), 0); // Send command to server
    
    // Receive file list
    char* file_list = malloc(1024); // Allocate buffer for file list
    int bytes_received = recv(server_fd, file_list, 1023, 0); // Receive file list
    if (bytes_received > 0) { // Check if data received
        file_list[bytes_received] = '\0'; // Null-terminate file list
    } else { // No data received
        free(file_list); // Free buffer
        file_list = NULL; // Set to NULL
    }
    
    close(server_fd); // Close server socket
    return file_list; // Return file list
}

int connect_to_server(int port) { // Connect to a storage server
    int sock_fd; // Socket file descriptor
    struct sockaddr_in server_addr; // Server address structure
    
    if ((sock_fd = socket(AF_INET, SOCK_STREAM, 0)) == -1) { // Create TCP socket
        perror("Socket creation failed"); // Print error if socket creation fails
        return -1; // Return failure
    }
    
    memset(&server_addr, 0, sizeof(server_addr)); // Clear server address structure
    server_addr.sin_family = AF_INET; // Set address family to IPv4
    server_addr.sin_port = htons(port); // Set port number
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1"); // Set server address to localhost
    
    if (connect(sock_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) == -1) { // Connect to server
        perror("Connection failed"); // Print error if connection fails
        close(sock_fd); // Close socket
        return -1; // Return failure
    }
    
    return sock_fd; // Return socket file descriptor
}

void create_directory_if_not_exists(const char* path) { // Create directory if it doesn't exist
    struct stat st = {0}; // Structure for directory stats
    if (stat(path, &st) == -1) { // Check if directory exists
        if (mkdir(path, 0755) == -1) { // Create directory with permissions
            perror("mkdir"); // Print error if mkdir fails
        } else { // Directory created successfully
            printf("Created directory: %s\n", path); // Log success
        }
    }
}

void sigchld_handler(int s) { // Handle SIGCHLD signal
    // Wait for all dead child processes
    while (waitpid(-1, NULL, WNOHANG) > 0); // Reap child processes without blocking
}
