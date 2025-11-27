#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>

#define SERVER_PORT 9031        // Define server port
#define SERVER_IP "127.0.0.1"   // Define server IP address
#define BUFFER_SIZE 4096        // Define buffer size for data transfer
#define MAX_COMMAND_LENGTH 1024 // Define maximum command length

// Function declarations
int connect_to_server();                                // Connect to S1 server
int validate_command(char *command);                    // Validate user command
void send_command(int server_fd, char *command);        // Send command to server
void handle_response(int server_fd);                    // Handle server response
int is_valid_file_extension(const char *filename);      // Check file extension
int file_exists(const char *filename);                  // Check if file exists
void print_usage();                                     // Print command usage information
void handle_upload_files(int server_fd, char *command); // Handle file upload
int send_file_to_server(int server_fd, char *filename); // Send file to server
void receive_file_from_server(int server_fd);           // Receive file from server
void handle_download_response(int server_fd);           // Handle download response
void handle_tar_response(int server_fd);                // Handle tar file response

int main()
{
    int server_fd;                    // Server file descriptor
    char command[MAX_COMMAND_LENGTH]; // Buffer for user command

    printf("=== S25 Distributed File System Client ===\n"); // Print client header
    printf("Connecting to S1 server...\n");                 // Log connection attempt

    // Connect to S1 server
    server_fd = connect_to_server(); // Establish connection
    if (server_fd == -1)
    {                                                                             // Check for connection failure
        printf("Failed to connect to server. Make sure S1 server is running.\n"); // Log error
        exit(1);                                                                  // Exit on failure
    }

    printf("Connected to S1 server successfully!\n"); // Log successful connection
    print_usage();                                    // Display usage information

    while (1)
    {                            // Main loop for command input
        printf("\ns25client$ "); // Print command prompt
        fflush(stdout);          // Flush output buffer

        // Read command from user
        if (fgets(command, sizeof(command), stdin) == NULL)
        {                                    // Read user input
            printf("Error reading input\n"); // Log input error
            continue;                        // Continue to next iteration
        }

        // Remove newline character
        command[strcspn(command, "\n")] = 0; // Remove trailing newline

        // Skip empty commands
        if (strlen(command) == 0)
        {             // Check for empty command
            continue; // Skip to next iteration
        }

        // Check for exit command
        if (strcmp(command, "exit") == 0 || strcmp(command, "quit") == 0)
        {                                             // Check for exit/quit
            printf("Disconnecting from server...\n"); // Log disconnection
            break;                                    // Exit loop
        }

        // Validate command syntax
        if (!validate_command(command))
        {                                                                           // Validate command
            printf("Invalid command syntax. Type 'help' for usage information.\n"); // Log invalid command
            continue;                                                               // Continue to next iteration
        }

        // Send command to server
        send_command(server_fd, command); // Send command to server

        // Handle server response based on command type
        if (strncmp(command, "downlf", 6) == 0)
        {                                        // Check for download command
            handle_download_response(server_fd); // Handle download response
        }
        else if (strncmp(command, "downltar", 8) == 0)
        {                                   // Check for tar download command
            handle_tar_response(server_fd); // Handle tar response
        }
        else
        {                               // Other commands
            handle_response(server_fd); // Handle general response
        }
    }

    close(server_fd);                 // Close server socket
    printf("Client disconnected.\n"); // Log disconnection
    return 0;                         // Return success
}

int connect_to_server()
{
    int sock_fd;                    // Socket file descriptor
    struct sockaddr_in server_addr; // Server address structure

    // Create socket
    if ((sock_fd = socket(AF_INET, SOCK_STREAM, 0)) == -1)
    {                                     // Create TCP socket
        perror("Socket creation failed"); // Print error
        return -1;                        // Return failure
    }

    // Configure server address
    memset(&server_addr, 0, sizeof(server_addr));       // Clear server address
    server_addr.sin_family = AF_INET;                   // Set address family to IPv4
    server_addr.sin_port = htons(SERVER_PORT);          // Set server port
    server_addr.sin_addr.s_addr = inet_addr(SERVER_IP); // Set server IP

    // Connect to server
    if (connect(sock_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1)
    {                                // Connect to server
        perror("Connection failed"); // Print error
        close(sock_fd);              // Close socket
        return -1;                   // Return failure
    }

    return sock_fd; // Return socket descriptor
}

int validate_command(char *command)
{
    char *token;                          // Token for parsing
    char *command_copy = strdup(command); // Copy of command for tokenizing
    int token_count = 0;                  // Count of tokens
    char *tokens[10];                     // Array to store tokens

    if (command_copy == NULL)
    {             // Check for memory allocation failure
        return 0; // Return failure
    }

    // Check for help command
    if (strcmp(command, "help") == 0)
    {                       // Check for help command
        print_usage();      // Display usage information
        free(command_copy); // Free command copy
        return 0;           // Return failure (no further processing)
    }

    // Tokenize the command
    token = strtok(command_copy, " "); // Get first token
    while (token != NULL && token_count < 10)
    {                                // Loop through tokens
        tokens[token_count] = token; // Store token
        token_count++;               // Increment token count
        token = strtok(NULL, " ");   // Get next token
    }

    if (token_count == 0)
    {                       // Check for empty command
        free(command_copy); // Free command copy
        return 0;           // Return failure
    }

    // Validate different commands
    if (strcmp(tokens[0], "uploadf") == 0)
    { // Check for upload command
        if (token_count < 3 || token_count > 5)
        {                                                                                  // Validate token count
            printf("Error: uploadf requires 1-3 filenames and a destination path\n");      // Log error
            printf("Usage: uploadf filename1 [filename2] [filename3] destination_path\n"); // Print usage
            free(command_copy);                                                            // Free command copy
            return 0;                                                                      // Return failure
        }

        // Check if files exist and have valid extensions
        for (int i = 1; i < token_count - 1; i++)
        { // Loop through filenames
            if (!file_exists(tokens[i]))
            {                                                                           // Check if file exists
                printf("Error: File '%s' not found in current directory\n", tokens[i]); // Log error
                free(command_copy);                                                     // Free command copy
                return 0;                                                               // Return failure
            }
            if (!is_valid_file_extension(tokens[i]))
            {                                                                                                     // Check file extension
                printf("Error: File '%s' has invalid extension. Only .c, .pdf, .txt, .zip allowed\n", tokens[i]); // Log error
                free(command_copy);                                                                               // Free command copy
                return 0;                                                                                         // Return failure
            }
        }

        // Check destination path format
        char *dest_path = tokens[token_count - 1]; // Get destination path
        if (strncmp(dest_path, "~S1", 3) != 0 && strncmp(dest_path, "~/S1", 4) != 0)
        {                                                                    // Validate path prefix
            printf("Error: Destination path must start with ~S1 or ~/S1\n"); // Log error
            free(command_copy);                                              // Free command copy
            return 0;                                                        // Return failure
        }
    }
    else if (strcmp(tokens[0], "downlf") == 0)
    { // Check for download command
        if (token_count < 2 || token_count > 3)
        {                                                     // Validate token count
            printf("Error: downlf requires 1-2 filenames\n"); // Log error
            printf("Usage: downlf filename1 [filename2]\n");  // Print usage
            free(command_copy);                               // Free command copy
            return 0;                                         // Return failure
        }

        // Validate file paths
        for (int i = 1; i < token_count; i++)
        { // Loop through file paths
            if (strncmp(tokens[i], "~S1", 3) != 0 && strncmp(tokens[i], "~/S1", 4) != 0)
            {                                                                             // Validate path prefix
                printf("Error: File path '%s' must start with ~S1 or ~/S1\n", tokens[i]); // Log error
                free(command_copy);                                                       // Free command copy
                return 0;                                                                 // Return failure
            }
        }
    }
    else if (strcmp(tokens[0], "removef") == 0)
    { // Check for remove command
        if (token_count < 2 || token_count > 3)
        {                                                      // Validate token count
            printf("Error: removef requires 1-2 filenames\n"); // Log error
            printf("Usage: removef filename1 [filename2]\n");  // Print usage
            free(command_copy);                                // Free command copy
            return 0;                                          // Return failure
        }

        // Validate file paths
        for (int i = 1; i < token_count; i++)
        { // Loop through file paths
            if (strncmp(tokens[i], "~S1", 3) != 0 && strncmp(tokens[i], "~/S1", 4) != 0)
            {                                                                             // Validate path prefix
                printf("Error: File path '%s' must start with ~S1 or ~/S1\n", tokens[i]); // Log error
                free(command_copy);                                                       // Free command copy
                return 0;                                                                 // Return failure
            }
        }
    }
    else if (strcmp(tokens[0], "downltar") == 0)
    { // Check for tar download command
        if (token_count != 2)
        {                                                               // Validate token count
            printf("Error: downltar requires exactly one file type\n"); // Log error
            printf("Usage: downltar filetype (.c/.txt/.pdf)\n");        // Print usage
            free(command_copy);                                         // Free command copy
            return 0;                                                   // Return failure
        }

        if (strcmp(tokens[1], ".c") != 0 && strcmp(tokens[1], ".txt") != 0 && strcmp(tokens[1], ".pdf") != 0)
        {                                                                                   // Validate file type
            printf("Error: Invalid file type. Only .c, .txt, .pdf allowed for downltar\n"); // Log error
            free(command_copy);                                                             // Free command copy
            return 0;                                                                       // Return failure
        }
    }
    else if (strcmp(tokens[0], "dispfnames") == 0)
    { // Check for display names command
        if (token_count != 2)
        {                                                                // Validate token count
            printf("Error: dispfnames requires exactly one pathname\n"); // Log error
            printf("Usage: dispfnames pathname\n");                      // Print usage
            free(command_copy);                                          // Free command copy
            return 0;                                                    // Return failure
        }

        if (strncmp(tokens[1], "~S1", 3) != 0 && strncmp(tokens[1], "~/S1", 4) != 0)
        {                                                        // Validate path prefix
            printf("Error: Path must start with ~S1 or ~/S1\n"); // Log error
            free(command_copy);                                  // Free command copy
            return 0;                                            // Return failure
        }
    }
    else
    {                                                                               // Unknown command
        printf("Error: Unknown command '%s'\n", tokens[0]);                         // Log unknown command
        printf("Valid commands: uploadf, downlf, removef, downltar, dispfnames\n"); // Print valid commands
        free(command_copy);                                                         // Free command copy
        return 0;                                                                   // Return failure
    }

    free(command_copy); // Free command copy
    return 1;           // Return success
}

void send_command(int server_fd, char *command)
{
    // First send the command
    if (send(server_fd, command, strlen(command), 0) == -1)
    {                          // Send command to server
        perror("Send failed"); // Print error
        return;                // Exit function
    }

    // Handle uploadf command specially - need to send files
    if (strncmp(command, "uploadf", 7) == 0)
    {                                            // Check for upload command
        handle_upload_files(server_fd, command); // Handle file upload
    }
}

void handle_upload_files(int server_fd, char *command)
{
    char *token;                          // Token for parsing
    char *command_copy = strdup(command); // Copy of command
    char *filenames[3];                   // Array for filenames
    int file_count = 0;                   // Count of files

    // Parse command to extract filenames
    token = strtok(command_copy, " "); // Skip "uploadf"
    token = strtok(NULL, " ");         // Get first filename

    // Get filenames (stop at destination path)
    while (token != NULL && file_count < 3)
    { // Loop through tokens
        if (strncmp(token, "~S1", 3) == 0 || strncmp(token, "~/S1", 4) == 0)
        {          // Check for destination path
            break; // Stop at destination path
        }
        filenames[file_count] = strdup(token); // Store filename
        file_count++;                          // Increment file count
        token = strtok(NULL, " ");             // Get next token
    }

    // Send each file to server
    for (int i = 0; i < file_count; i++)
    {                                  // Loop through files
        char *filename = filenames[i]; // Get current filename

        // Wait for server ready signal
        char response[64];                              // Buffer for server response
        recv(server_fd, response, sizeof(response), 0); // Receive server response

        if (strncmp(response, "READY_FOR_FILE", 14) == 0)
        { // Check for ready signal
            // Send the file
            if (!send_file_to_server(server_fd, filename))
            {                                                  // Send file
                printf("Failed to send file: %s\n", filename); // Log error
            }
        }

        free(filenames[i]); // Free filename memory
    }

    free(command_copy); // Free command copy
}

int send_file_to_server(int server_fd, char *filename)
{
    FILE *file = fopen(filename, "rb"); // Open file in binary read mode
    if (file == NULL)
    {                                                       // Check if file opened
        printf("Error: Cannot open file '%s'\n", filename); // Log error
        return 0;                                           // Return failure
    }

    // Get file size
    fseek(file, 0, SEEK_END);     // Move to end of file
    long file_size = ftell(file); // Get file size
    fseek(file, 0, SEEK_SET);     // Move back to start

    // Send file size first
    send(server_fd, &file_size, sizeof(file_size), 0); // Send file size

    // Send file data
    char buffer[BUFFER_SIZE]; // Buffer for file data
    size_t bytes_read;        // Number of bytes read
    long total_sent = 0;      // Track sent bytes

    while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, file)) > 0)
    { // Read file chunks
        if (send(server_fd, buffer, bytes_read, 0) == -1)
        {                                        // Send chunk
            printf("Error sending file data\n"); // Log error
            fclose(file);                        // Close file
            return 0;                            // Return failure
        }
        total_sent += bytes_read; // Update sent bytes
    }

    fclose(file);                                                // Close file
    printf("Sent file '%s' (%ld bytes)\n", filename, file_size); // Log successful send
    return 1;                                                    // Return success
}

void handle_download_response(int server_fd)
{
    int file_count; // Number of files to download

    // Receive file count
    if (recv(server_fd, &file_count, sizeof(file_count), 0) <= 0)
    {                                           // Receive file count
        printf("Error receiving file count\n"); // Log error
        return;                                 // Exit function
    }

    printf("Downloading %d file(s)...\n", file_count); // Log number of files

    for (int i = 0; i < file_count; i++)
    {                                        // Loop through files
        receive_file_from_server(server_fd); // Receive each file
    }
}

void handle_tar_response(int server_fd)
{
    char filename[256]; // Buffer for filename
    long file_size;     // File size

    // Receive filename
    if (recv(server_fd, filename, sizeof(filename), 0) <= 0)
    { // Receive filename
        // Might be an error message instead
        char error_msg[BUFFER_SIZE];                      // Buffer for error message
        recv(server_fd, error_msg, sizeof(error_msg), 0); // Receive error message
        printf("%s", error_msg);                          // Print error
        return;                                           // Exit function
    }

    // Check if it's actually a filename (should end with .tar)
    if (strstr(filename, ".tar") == NULL)
    {                           // Check for .tar extension
        printf("%s", filename); // Print error message
        return;                 // Exit function
    }

    // Receive file size
    recv(server_fd, &file_size, sizeof(file_size), 0); // Receive file size

    if (file_size <= 0)
    {                                             // Check for invalid file size
        printf("Error: Invalid tar file size\n"); // Log error
        return;                                   // Exit function
    }

    // Create and write tar file
    FILE *file = fopen(filename, "wb"); // Open file in binary write mode
    if (file == NULL)
    {                                                           // Check if file opened
        printf("Error: Cannot create tar file %s\n", filename); // Log error
        return;                                                 // Exit function
    }

    char buffer[BUFFER_SIZE]; // Buffer for file data
    long bytes_received = 0;  // Track received bytes
    int chunk_size;           // Size of received chunk

    while (bytes_received < file_size)
    {                                                         // Loop until all data received
        chunk_size = recv(server_fd, buffer, BUFFER_SIZE, 0); // Receive chunk
        if (chunk_size <= 0)
            break; // Exit on error

        fwrite(buffer, 1, chunk_size, file); // Write chunk to file
        bytes_received += chunk_size;        // Update received bytes
    }

    fclose(file);                                                         // Close file
    printf("Downloaded tar file: %s (%ld bytes)\n", filename, file_size); // Log successful download
}

void handle_response(int server_fd)
{
    char buffer[BUFFER_SIZE]; // Buffer for response
    int bytes_received;       // Number of bytes received

    bytes_received = recv(server_fd, buffer, BUFFER_SIZE - 1, 0); // Receive response
    if (bytes_received > 0)
    {                                  // Check if data received
        buffer[bytes_received] = '\0'; // Null-terminate response
        printf("%s", buffer);          // Print response
    }
    else if (bytes_received == 0)
    {                                    // Server disconnected
        printf("Server disconnected\n"); // Log disconnection
    }
    else
    {                             // Receive error
        perror("Receive failed"); // Print error
    }
}

void receive_file_from_server(int server_fd)
{
    char filename[256]; // Buffer for filename
    long file_size;     // File size

    // Receive filename
    recv(server_fd, filename, sizeof(filename), 0); // Receive filename

    // Receive file size
    recv(server_fd, &file_size, sizeof(file_size), 0); // Receive file size

    if (file_size < 0)
    {                                                     // Check for file not found
        printf("Error: File not found - %s\n", filename); // Log error
        return;                                           // Exit function
    }

    // Create and write file
    FILE *file = fopen(filename, "wb"); // Open file in binary write mode
    if (file == NULL)
    {                                                       // Check if file opened
        printf("Error: Cannot create file %s\n", filename); // Log error
        return;                                             // Exit function
    }

    char buffer[BUFFER_SIZE]; // Buffer for file data
    long bytes_received = 0;  // Track received bytes
    int chunk_size;           // Size of received chunk

    while (bytes_received < file_size)
    {                                                         // Loop until all data received
        chunk_size = recv(server_fd, buffer, BUFFER_SIZE, 0); // Receive chunk
        if (chunk_size <= 0)
            break; // Exit on error

        fwrite(buffer, 1, chunk_size, file); // Write chunk to file
        bytes_received += chunk_size;        // Update received bytes
    }

    fclose(file);                                                // Close file
    printf("Downloaded: %s (%ld bytes)\n", filename, file_size); // Log successful download
}

int is_valid_file_extension(const char *filename)
{
    const char *extensions[] = {".c", ".pdf", ".txt", ".zip"}; // Valid extensions
    int num_extensions = 4;                                    // Number of valid extensions

    const char *dot = strrchr(filename, '.'); // Find last dot in filename
    if (dot == NULL)
    {             // Check if extension exists
        return 0; // Return failure
    }

    for (int i = 0; i < num_extensions; i++)
    { // Loop through valid extensions
        if (strcmp(dot, extensions[i]) == 0)
        {             // Check if extension matches
            return 1; // Return success
        }
    }

    return 0; // Return failure
}

int file_exists(const char *filename)
{
    struct stat st;                                           // Stat structure for file
    return (stat(filename, &st) == 0 && S_ISREG(st.st_mode)); // Check if file exists and is regular
}

void print_usage()
{
    printf("\n=== Available Commands ===\n");                                  // Print header
    printf("1. uploadf filename1 [filename2] [filename3] destination_path\n"); // Print upload command
    printf("   - Upload 1-3 files to the server\n");                           // Describe upload
    printf("   - Files must have extensions: .c, .pdf, .txt, .zip\n");         // List valid extensions
    printf("   - Example: uploadf test.c sample.pdf ~/S1/folder1\n\n");        // Example usage

    printf("2. downlf filename1 [filename2]\n");                                    // Print download command
    printf("   - Download 1-2 files from the server\n");                            // Describe download
    printf("   - Example: downlf ~/S1/folder1/test.c ~/S1/folder1/sample.pdf\n\n"); // Example usage

    printf("3. removef filename1 [filename2]\n");            // Print remove command
    printf("   - Remove 1-2 files from the server\n");       // Describe remove
    printf("   - Example: removef ~/S1/folder1/test.c\n\n"); // Example usage

    printf("4. downltar filetype\n");                                      // Print tar download command
    printf("   - Download tar file of specified type (.c, .txt, .pdf)\n"); // Describe tar download
    printf("   - Example: downltar .c\n\n");                               // Example usage

    printf("5. dispfnames pathname\n");                            // Print display names command
    printf("   - Display filenames in the specified directory\n"); // Describe display names
    printf("   - Example: dispfnames ~/S1/folder1\n\n");           // Example usage

    printf("6. help - Show this usage information\n"); // Print help command
    printf("7. exit/quit - Disconnect from server\n"); // Print exit commands
    printf("================================\n");      // Print footer
}
