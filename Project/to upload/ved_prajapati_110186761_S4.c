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

#define PORT 9034        // Define S4 server port
#define BUFFER_SIZE 4096 // Define buffer size
#define MAX_CLIENTS 10   // Define maximum clients

// Function declarations
void handle_client(int client_fd);                     // Handle client connection
void handle_store_file(int client_fd, char *command);  // Handle file storage
void handle_get_file(int client_fd, char *command);    // Handle file retrieval
void handle_delete_file(int client_fd, char *command); // Handle file deletion
void handle_create_tar(int client_fd, char *command);  // Handle tar file creation
void handle_list_files(int client_fd, char *command);  // Handle file listing
void create_directory_if_not_exists(const char *path); // Create directory if needed
void sigchld_handler(int s);                           // Handle SIGCHLD signal

int main()
{
    int server_fd, client_fd;                    // Server and client file descriptors
    struct sockaddr_in server_addr, client_addr; // Server and client address structures
    socklen_t client_len = sizeof(client_addr);  // Size of client address
    pid_t pid;                                   // Process ID for forking

    // Set up signal handler
    struct sigaction sa;             // Signal action structure
    sa.sa_handler = sigchld_handler; // Set handler function
    sigemptyset(&sa.sa_mask);        // Clear signal mask
    sa.sa_flags = SA_RESTART;        // Enable restart of system calls
    if (sigaction(SIGCHLD, &sa, NULL) == -1)
    {                        // Register signal handler
        perror("sigaction"); // Print error
        exit(1);             // Exit on failure
    }

    // Create socket
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == -1)
    {                                     // Create TCP socket
        perror("Socket creation failed"); // Print error
        exit(1);                          // Exit on failure
    }

    // Set socket options
    int opt = 1; // Option for socket reuse
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1)
    {                                // Set socket option
        perror("Setsockopt failed"); // Print error
        exit(1);                     // Exit on failure
    }

    // Configure server address
    memset(&server_addr, 0, sizeof(server_addr)); // Clear server address
    server_addr.sin_family = AF_INET;             // Set address family to IPv4
    server_addr.sin_addr.s_addr = INADDR_ANY;     // Bind to any address
    server_addr.sin_port = htons(PORT);           // Set port number

    // Bind socket
    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1)
    {                          // Bind socket to address
        perror("Bind failed"); // Print error
        exit(1);               // Exit on failure
    }

    // Listen for connections
    if (listen(server_fd, MAX_CLIENTS) == -1)
    {                            // Listen for incoming connections
        perror("Listen failed"); // Print error
        exit(1);                 // Exit on failure
    }

    // Create S4 directory
    const char *home = getenv("HOME");                   // Get home directory
    char dir_path[1024];                                 // Buffer for directory path
    snprintf(dir_path, sizeof(dir_path), "%s/S4", home); // Construct S4 directory path
    create_directory_if_not_exists(dir_path);            // Create directory if needed

    printf("S4 Server (Zip Storage) listening on port %d...\n", PORT); // Log server start

    while (1)
    {                                                                                // Infinite loop for accepting connections
        client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len); // Accept connection
        if (client_fd == -1)
        { // Check for accept failure
            if (errno == EINTR)
                continue;            // Continue if interrupted
            perror("Accept failed"); // Print error
            continue;                // Continue to next iteration
        }

        printf("S1 connected to S4\n"); // Log client connection

        pid = fork(); // Create child process
        if (pid == -1)
        {                          // Check for fork failure
            perror("Fork failed"); // Print error
            close(client_fd);      // Close client socket
            continue;              // Continue to next iteration
        }
        else if (pid == 0)
        {                             // Child process
            close(server_fd);         // Close server socket
            handle_client(client_fd); // Handle client
            close(client_fd);         // Close client socket
            exit(0);                  // Exit child process
        }
        else
        {                     // Parent process
            close(client_fd); // Close client socket
        }
    }

    close(server_fd); // Close server socket
    return 0;         // Return success
}

void handle_client(int client_fd)
{
    char buffer[BUFFER_SIZE]; // Buffer for receiving data
    int bytes_received;       // Number of bytes received

    printf("S4 Child process %d handling S1 request\n", getpid()); // Log child process ID

    while (1)
    {                                                                 // Loop to handle client commands
        memset(buffer, 0, BUFFER_SIZE);                               // Clear buffer
        bytes_received = recv(client_fd, buffer, BUFFER_SIZE - 1, 0); // Receive command
        if (bytes_received <= 0)
        { // Check for receive error or disconnection
            if (bytes_received == 0)
            {                                        // Client disconnected
                printf("S1 disconnected from S4\n"); // Log disconnection
            }
            else
            {                             // Receive error
                perror("Receive failed"); // Print error
            }
            break; // Exit loop
        }

        buffer[bytes_received] = '\0';               // Null-terminate received data
        printf("S4 received command: %s\n", buffer); // Log received command

        if (strncmp(buffer, "STORE", 5) == 0)
        {                                         // Check for STORE command
            handle_store_file(client_fd, buffer); // Handle file storage
        }
        else if (strncmp(buffer, "GET", 3) == 0)
        {                                       // Check for GET command
            handle_get_file(client_fd, buffer); // Handle file retrieval
        }
        else if (strncmp(buffer, "DELETE", 6) == 0)
        {                                          // Check for DELETE command
            handle_delete_file(client_fd, buffer); // Handle file deletion
        }
        else if (strncmp(buffer, "TAR", 3) == 0)
        {                                         // Check for TAR command
            handle_create_tar(client_fd, buffer); // Handle tar creation
        }
        else if (strncmp(buffer, "LIST", 4) == 0)
        {                                         // Check for LIST command
            handle_list_files(client_fd, buffer); // Handle file listing
        }
        else
        {                                                     // Unknown command
            char error_msg[] = "Unknown command\n";           // Error message
            send(client_fd, error_msg, strlen(error_msg), 0); // Send error to client
        }
    }
}

void handle_store_file(int client_fd, char *command)
{
    char filename[256];  // Buffer for filename
    char dest_path[512]; // Buffer for destination path

    if (sscanf(command, "STORE %s %s", filename, dest_path) != 2)
    {                                                               // Parse command
        char error_msg[] = "Error: Invalid STORE command format\n"; // Error message
        send(client_fd, error_msg, strlen(error_msg), 0);           // Send error to client
        return;                                                     // Exit function
    }

    char local_dest_path[512];         // Buffer for local path
    const char *home = getenv("HOME"); // Get home directory
    if (strncmp(dest_path, "~/S1", 4) == 0)
    {                                                             // Check for ~/S1 prefix
        sprintf(local_dest_path, "%s/S4%s", home, dest_path + 4); // Convert to S4 path
    }
    else if (strncmp(dest_path, "~S1", 3) == 0)
    {                                                             // Check for ~S1 prefix
        sprintf(local_dest_path, "%s/S4%s", home, dest_path + 3); // Convert to S4 path
    }
    else
    {                                       // No conversion needed
        strcpy(local_dest_path, dest_path); // Copy path as is
    }

    char mkdir_command[600];                                // Buffer for mkdir command
    sprintf(mkdir_command, "mkdir -p %s", local_dest_path); // Construct mkdir command
    system(mkdir_command);                                  // Execute mkdir command

    char ready_msg[] = "READY_FOR_FILE";              // Ready message
    send(client_fd, ready_msg, strlen(ready_msg), 0); // Send ready signal

    long file_size; // File size variable
    if (recv(client_fd, &file_size, sizeof(file_size), 0) <= 0)
    {                                            // Receive file size
        printf("Failed to receive file size\n"); // Log error
        return;                                  // Exit function
    }

    char file_path[600];                                    // Buffer for file path
    sprintf(file_path, "%s/%s", local_dest_path, filename); // Construct full file path

    FILE *file = fopen(file_path, "wb"); // Open file in binary write mode
    if (file == NULL)
    {                                                     // Check if file opened
        char error_msg[] = "Error: Cannot create file\n"; // Error message
        send(client_fd, error_msg, strlen(error_msg), 0); // Send error to client
        return;                                           // Exit function
    }

    char buffer[BUFFER_SIZE]; // Buffer for file data
    long bytes_received = 0;  // Track received bytes
    int chunk_size;           // Size of received chunk

    while (bytes_received < file_size)
    {                                                         // Loop until all data received
        chunk_size = recv(client_fd, buffer, BUFFER_SIZE, 0); // Receive chunk
        if (chunk_size <= 0)
        {                                          // Check for receive error
            printf("Error receiving file data\n"); // Log error
            fclose(file);                          // Close file
            unlink(file_path);                     // Delete incomplete file
            return;                                // Exit function
        }

        fwrite(buffer, 1, chunk_size, file); // Write chunk to file
        bytes_received += chunk_size;        // Update received bytes
    }

    fclose(file);                                                        // Close file
    printf("S4 stored zip file: %s (%ld bytes)\n", filename, file_size); // Log successful storage
    char success_msg[] = "File stored successfully\n";                   // Success message
    send(client_fd, success_msg, strlen(success_msg), 0);                // Send success to client
}

void handle_get_file(int client_fd, char *command)
{
    char filepath[512]; // Buffer for file path

    if (sscanf(command, "GET %s", filepath) != 1)
    {                                                             // Parse command
        char error_msg[] = "Error: Invalid GET command format\n"; // Error message
        send(client_fd, error_msg, strlen(error_msg), 0);         // Send error to client
        return;                                                   // Exit function
    }

    char local_path[512];              // Buffer for local path
    const char *home = getenv("HOME"); // Get home directory
    if (strncmp(filepath, "~/S1", 4) == 0)
    {                                                       // Check for ~/S1 prefix
        sprintf(local_path, "%s/S4%s", home, filepath + 4); // Convert to S4 path
    }
    else if (strncmp(filepath, "~S1", 3) == 0)
    {                                                       // Check for ~S1 prefix
        sprintf(local_path, "%s/S4%s", home, filepath + 3); // Convert to S4 path
    }
    else
    {                                 // No conversion needed
        strcpy(local_path, filepath); // Copy path as is
    }

    char *filename = strrchr(filepath, '/'); // Extract filename
    if (filename)
        filename++;
    else
        filename = filepath; // Handle no slash case

    send(client_fd, filename, strlen(filename) + 1, 0); // Send filename to client

    FILE *file = fopen(local_path, "rb"); // Open file in binary read mode
    if (file == NULL)
    {                                                        // Check if file opened
        long error_size = -1;                                // Error size indicator
        send(client_fd, &error_size, sizeof(error_size), 0); // Send error size
        printf("S4: File not found: %s\n", local_path);      // Log error
        return;                                              // Exit function
    }

    fseek(file, 0, SEEK_END);                          // Move to end of file
    long file_size = ftell(file);                      // Get file size
    fseek(file, 0, SEEK_SET);                          // Move back to start
    send(client_fd, &file_size, sizeof(file_size), 0); // Send file size

    char buffer[BUFFER_SIZE]; // Buffer for file data
    size_t bytes_read;        // Number of bytes read
    while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, file)) > 0)
    {                                           // Read file chunks
        send(client_fd, buffer, bytes_read, 0); // Send chunk to client
    }

    fclose(file);                                                      // Close file
    printf("S4 sent zip file: %s (%ld bytes)\n", filename, file_size); // Log successful send
}

void handle_delete_file(int client_fd, char *command)
{
    char filepath[512]; // Buffer for file path

    if (sscanf(command, "DELETE %s", filepath) != 1)
    {                                                                // Parse command
        char error_msg[] = "Error: Invalid DELETE command format\n"; // Error message
        send(client_fd, error_msg, strlen(error_msg), 0);            // Send error to client
        return;                                                      // Exit function
    }

    char local_path[512];              // Buffer for local path
    const char *home = getenv("HOME"); // Get home directory
    if (strncmp(filepath, "~/S1", 4) == 0)
    {                                                       // Check for ~/S1 prefix
        sprintf(local_path, "%s/S4%s", home, filepath + 4); // Convert to S4 path
    }
    else if (strncmp(filepath, "~S1", 3) == 0)
    {                                                       // Check for ~S1 prefix
        sprintf(local_path, "%s/S4%s", home, filepath + 3); // Convert to S4 path
    }
    else
    {                                 // No conversion needed
        strcpy(local_path, filepath); // Copy path as is
    }

    if (unlink(local_path) == 0)
    {                                                         // Delete file
        char success_msg[] = "Delete success\n";              // Success message
        send(client_fd, success_msg, strlen(success_msg), 0); // Send success to client
        printf("S4 deleted zip file: %s\n", local_path);      // Log successful deletion
    }
    else
    {                                                          // Deletion failed
        char error_msg[] = "Delete failed: File not found\n";  // Error message
        send(client_fd, error_msg, strlen(error_msg), 0);      // Send error to client
        printf("S4: Failed to delete file: %s\n", local_path); // Log error
    }
}

void handle_create_tar(int client_fd, char *command)
{
    char filetype[16]; // Buffer for file type

    if (sscanf(command, "TAR %s", filetype) != 1)
    {                                                             // Parse command
        char error_msg[] = "Error: Invalid TAR command format\n"; // Error message
        send(client_fd, error_msg, strlen(error_msg), 0);         // Send error to client
        return;                                                   // Exit function
    }

    const char *home = getenv("HOME");     // Get home directory
    char tar_path[512];                    // Buffer for tar file path
    sprintf(tar_path, "%s/zip.tar", home); // Construct tar file path

    char tar_command[1024];                                                                             // Buffer for tar command
    sprintf(tar_command, "find %s/S4 -name '*.zip' -exec tar -rf %s {} + 2>/dev/null", home, tar_path); // Construct tar command
    system(tar_command);                                                                                // Execute tar command

    FILE *tar_file = fopen(tar_path, "rb"); // Open tar file
    if (tar_file != NULL)
    {                                                       // Check if file opened
        char filename[] = "zip.tar";                        // Tar filename
        send(client_fd, filename, strlen(filename) + 1, 0); // Send filename

        fseek(tar_file, 0, SEEK_END);                      // Move to end of file
        long file_size = ftell(tar_file);                  // Get file size
        fseek(tar_file, 0, SEEK_SET);                      // Move back to start
        send(client_fd, &file_size, sizeof(file_size), 0); // Send file size

        char buffer[BUFFER_SIZE]; // Buffer for file data
        size_t bytes_read;        // Number of bytes read
        while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, tar_file)) > 0)
        {                                           // Read file chunks
            send(client_fd, buffer, bytes_read, 0); // Send chunk to client
        }

        fclose(tar_file);            // Close tar file
        unlink(tar_path);            // Delete temporary tar file
        printf("S4 sent zip.tar\n"); // Log successful send
    }
    else
    {                                                       // File opening failed
        char error_msg[] = "Error creating zip tar file\n"; // Error message
        send(client_fd, error_msg, strlen(error_msg), 0);   // Send error to client
    }
}

void handle_list_files(int client_fd, char *command)
{
    char pathname[512]; // Buffer for pathname

    if (sscanf(command, "LIST %s", pathname) != 1)
    {                                                              // Parse command
        char error_msg[] = "Error: Invalid LIST command format\n"; // Error message
        send(client_fd, error_msg, strlen(error_msg), 0);          // Send error to client
        return;                                                    // Exit function
    }

    char local_path[512];              // Buffer for local path
    const char *home = getenv("HOME"); // Get home directory
    if (strncmp(pathname, "~/S1", 4) == 0)
    {                                                       // Check for ~/S1 prefix
        sprintf(local_path, "%s/S4%s", home, pathname + 4); // Convert to S4 path
    }
    else if (strncmp(pathname, "~S1", 3) == 0)
    {                                                       // Check for ~S1 prefix
        sprintf(local_path, "%s/S4%s", home, pathname + 3); // Convert to S4 path
    }
    else
    {                                 // No conversion needed
        strcpy(local_path, pathname); // Copy path as is
    }

    char file_list[1024] = "";      // Buffer for file list
    DIR *dir = opendir(local_path); // Open directory
    if (dir != NULL)
    {                         // Check if directory opened
        struct dirent *entry; // Directory entry
        while ((entry = readdir(dir)) != NULL)
        { // Read directory entries
            if (entry->d_type == DT_REG)
            {                                            // Check for regular file
                char *ext = strrchr(entry->d_name, '.'); // Get file extension
                if (ext && strcmp(ext, ".zip") == 0)
                { // Check for .zip extension
                    if (strlen(file_list) > 0)
                        strcat(file_list, "\n");      // Add newline if not first
                    strcat(file_list, entry->d_name); // Append filename
                }
            }
        }
        closedir(dir); // Close directory
    }

    if (strlen(file_list) == 0)
    {                                            // Check if list is empty
        strcpy(file_list, "No zip files found"); // Set empty list message
    }

    send(client_fd, file_list, strlen(file_list), 0);           // Send file list to client
    printf("S4 sent zip file list for path: %s\n", local_path); // Log successful send
}

void create_directory_if_not_exists(const char *path)
{
    struct stat st = {0}; // Stat structure for directory
    if (stat(path, &st) == -1)
    { // Check if directory exists
        if (mkdir(path, 0755) == -1)
        {                    // Create directory with permissions
            perror("mkdir"); // Print error
        }
        else
        {                                            // Directory created
            printf("Created directory: %s\n", path); // Log directory creation
        }
    }
}

void sigchld_handler(int s)
{
    while (waitpid(-1, NULL, WNOHANG) > 0)
        ; // Reap zombie processes
}
