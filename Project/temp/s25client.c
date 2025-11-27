#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>

#define SERVER_PORT 8080
#define SERVER_IP "127.0.0.1"
#define BUFFER_SIZE 4096
#define MAX_COMMAND_LENGTH 1024

// Function declarations
int connect_to_server();
int validate_command(char* command);
void send_command(int server_fd, char* command);
void handle_response(int server_fd);
int is_valid_file_extension(const char* filename);
int file_exists(const char* filename);
void print_usage();
void handle_upload_files(int server_fd, char* command);
int send_file_to_server(int server_fd, char* filename);

int main() {
    int server_fd;
    char command[MAX_COMMAND_LENGTH];
    
    printf("=== S25 Distributed File System Client ===\n");
    printf("Connecting to S1 server...\n");
    
    // Connect to S1 server
    server_fd = connect_to_server();
    if (server_fd == -1) {
        printf("Failed to connect to server. Make sure S1 server is running.\n");
        exit(1);
    }
    
    printf("Connected to S1 server successfully!\n");
    print_usage();
    
    while (1) {
        printf("\ns25client$ ");
        fflush(stdout);
        
        // Read command from user
        if (fgets(command, sizeof(command), stdin) == NULL) {
            printf("Error reading input\n");
            continue;
        }
        
        // Remove newline character
        command[strcspn(command, "\n")] = 0;
        
        // Skip empty commands
        if (strlen(command) == 0) {
            continue;
        }
        
        // Check for exit command
        if (strcmp(command, "exit") == 0 || strcmp(command, "quit") == 0) {
            printf("Disconnecting from server...\n");
            break;
        }
        
        // Validate command syntax
        if (!validate_command(command)) {
            printf("Invalid command syntax. Type 'help' for usage information.\n");
            continue;
        }
        
        // Send command to server
        send_command(server_fd, command);
        
        // Handle server response
        handle_response(server_fd);
    }
    
    close(server_fd);
    printf("Client disconnected.\n");
    return 0;
}

int connect_to_server() {
    int sock_fd;
    struct sockaddr_in server_addr;
    
    // Create socket
    if ((sock_fd = socket(AF_INET, SOCK_STREAM, 0)) == -1) {
        perror("Socket creation failed");
        return -1;
    }
    
    // Configure server address
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);
    server_addr.sin_addr.s_addr = inet_addr(SERVER_IP);
    
    // Connect to server
    if (connect(sock_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) == -1) {
        perror("Connection failed");
        close(sock_fd);
        return -1;
    }
    
    return sock_fd;
}

int validate_command(char* command) {
    char* token;
    char* command_copy = strdup(command);
    int token_count = 0;
    char* tokens[10]; // Maximum expected tokens
    
    if (command_copy == NULL) {
        return 0;
    }
    
    // Check for help command
    if (strcmp(command, "help") == 0) {
        print_usage();
        free(command_copy);
        return 0; // Don't send help to server
    }
    
    // Tokenize the command
    token = strtok(command_copy, " ");
    while (token != NULL && token_count < 10) {
        tokens[token_count] = token;
        token_count++;
        token = strtok(NULL, " ");
    }
    
    if (token_count == 0) {
        free(command_copy);
        return 0;
    }
    
    // Validate different commands
    if (strcmp(tokens[0], "uploadf") == 0) {
        // uploadf filename1 [filename2] [filename3] destination_path
        if (token_count < 3 || token_count > 5) {
            printf("Error: uploadf requires 1-3 filenames and a destination path\n");
            printf("Usage: uploadf filename1 [filename2] [filename3] destination_path\n");
            free(command_copy);
            return 0;
        }
        
        // Check if files exist and have valid extensions
        for (int i = 1; i < token_count - 1; i++) {
            if (!file_exists(tokens[i])) {
                printf("Error: File '%s' not found in current directory\n", tokens[i]);
                free(command_copy);
                return 0;
            }
            if (!is_valid_file_extension(tokens[i])) {
                printf("Error: File '%s' has invalid extension. Only .c, .pdf, .txt, .zip allowed\n", tokens[i]);
                free(command_copy);
                return 0;
            }
        }
        
        // Check destination path format
        char* dest_path = tokens[token_count - 1];
        if (strncmp(dest_path, "~S1", 3) != 0 && strncmp(dest_path, "~/S1", 4) != 0) {
            printf("Error: Destination path must start with ~S1 or ~/S1\n");
            free(command_copy);
            return 0;
        }
        
    } else if (strcmp(tokens[0], "downlf") == 0) {
        // downlf filename1 [filename2]
        if (token_count < 2 || token_count > 3) {
            printf("Error: downlf requires 1-2 filenames\n");
            printf("Usage: downlf filename1 [filename2]\n");
            free(command_copy);
            return 0;
        }
        
        // Validate file paths
        for (int i = 1; i < token_count; i++) {
            if (strncmp(tokens[i], "~S1", 3) != 0 && strncmp(tokens[i], "~/S1", 4) != 0) {
                printf("Error: File path '%s' must start with ~S1 or ~/S1\n", tokens[i]);
                free(command_copy);
                return 0;
            }
        }
        
    } else if (strcmp(tokens[0], "removef") == 0) {
        // removef filename1 [filename2]
        if (token_count < 2 || token_count > 3) {
            printf("Error: removef requires 1-2 filenames\n");
            printf("Usage: removef filename1 [filename2]\n");
            free(command_copy);
            return 0;
        }
        
        // Validate file paths
        for (int i = 1; i < token_count; i++) {
            if (strncmp(tokens[i], "~S1", 3) != 0 && strncmp(tokens[i], "~/S1", 4) != 0) {
                printf("Error: File path '%s' must start with ~S1 or ~/S1\n", tokens[i]);
                free(command_copy);
                return 0;
            }
        }
        
    } else if (strcmp(tokens[0], "downltar") == 0) {
        // downltar filetype
        if (token_count != 2) {
            printf("Error: downltar requires exactly one file type\n");
            printf("Usage: downltar filetype (.c/.txt/.pdf)\n");
            free(command_copy);
            return 0;
        }
        
        if (strcmp(tokens[1], ".c") != 0 && strcmp(tokens[1], ".txt") != 0 && strcmp(tokens[1], ".pdf") != 0) {
            printf("Error: Invalid file type. Only .c, .txt, .pdf allowed for downltar\n");
            free(command_copy);
            return 0;
        }
        
    } else if (strcmp(tokens[0], "dispfnames") == 0) {
        // dispfnames pathname
        if (token_count != 2) {
            printf("Error: dispfnames requires exactly one pathname\n");
            printf("Usage: dispfnames pathname\n");
            free(command_copy);
            return 0;
        }
        
        if (strncmp(tokens[1], "~S1", 3) != 0 && strncmp(tokens[1], "~/S1", 4) != 0) {
            printf("Error: Path must start with ~S1 or ~/S1\n");
            free(command_copy);
            return 0;
        }
        
    } else {
        printf("Error: Unknown command '%s'\n", tokens[0]);
        printf("Valid commands: uploadf, downlf, removef, downltar, dispfnames\n");
        free(command_copy);
        return 0;
    }
    
    free(command_copy);
    return 1;
}

void send_command(int server_fd, char* command) {
    // First send the command
    if (send(server_fd, command, strlen(command), 0) == -1) {
        perror("Send failed");
        return;
    }
    
    // Handle uploadf command specially - need to send files
    if (strncmp(command, "uploadf", 7) == 0) {
        handle_upload_files(server_fd, command);
    }
}

void handle_upload_files(int server_fd, char* command) {
    char* token;
    char* command_copy = strdup(command);
    char* filenames[3];
    int file_count = 0;
    
    // Parse command to extract filenames
    token = strtok(command_copy, " ");
    token = strtok(NULL, " "); // Skip "uploadf"
    
    // Get filenames (stop at destination path)
    while (token != NULL && file_count < 3) {
        if (strncmp(token, "~S1", 3) == 0 || strncmp(token, "~/S1", 4) == 0) {
            // This is the destination path, stop here
            break;
        }
        filenames[file_count] = strdup(token);
        file_count++;
        token = strtok(NULL, " ");
    }
    
    // Send each file to server
    for (int i = 0; i < file_count; i++) {
        char* filename = filenames[i];
        
        // Wait for server ready signal
        char response[64];
        recv(server_fd, response, sizeof(response), 0);
        
        if (strncmp(response, "READY_FOR_FILE", 14) == 0) {
            // Send the file
            if (!send_file_to_server(server_fd, filename)) {
                printf("Failed to send file: %s\n", filename);
            }
        }
        
        free(filenames[i]);
    }
    
    free(command_copy);
}

int send_file_to_server(int server_fd, char* filename) {
    FILE* file = fopen(filename, "rb");
    if (file == NULL) {
        printf("Error: Cannot open file '%s'\n", filename);
        return 0;
    }
    
    // Get file size
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    fseek(file, 0, SEEK_SET);
    
    // Send file size first
    send(server_fd, &file_size, sizeof(file_size), 0);
    
    // Send file data
    char buffer[BUFFER_SIZE];
    size_t bytes_read;
    long total_sent = 0;
    
    while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, file)) > 0) {
        if (send(server_fd, buffer, bytes_read, 0) == -1) {
            printf("Error sending file data\n");
            fclose(file);
            return 0;
        }
        total_sent += bytes_read;
    }
    
    fclose(file);
    printf("Sent file '%s' (%ld bytes)\n", filename, file_size);
    return 1;
}

void handle_response(int server_fd) {
    char buffer[BUFFER_SIZE];
    int bytes_received;
    
    // Receive response from server
    bytes_received = recv(server_fd, buffer, BUFFER_SIZE - 1, 0);
    if (bytes_received > 0) {
        buffer[bytes_received] = '\0';
        printf("%s", buffer);
    } else if (bytes_received == 0) {
        printf("Server disconnected\n");
    } else {
        perror("Receive failed");
    }
}

int is_valid_file_extension(const char* filename) {
    const char* extensions[] = {".c", ".pdf", ".txt", ".zip"};
    int num_extensions = 4;
    
    const char* dot = strrchr(filename, '.');
    if (dot == NULL) {
        return 0;
    }
    
    for (int i = 0; i < num_extensions; i++) {
        if (strcmp(dot, extensions[i]) == 0) {
            return 1;
        }
    }
    
    return 0;
}

int file_exists(const char* filename) {
    struct stat st;
    return (stat(filename, &st) == 0 && S_ISREG(st.st_mode));
}

void print_usage() {
    printf("\n=== Available Commands ===\n");
    printf("1. uploadf filename1 [filename2] [filename3] destination_path\n");
    printf("   - Upload 1-3 files to the server\n");
    printf("   - Files must have extensions: .c, .pdf, .txt, .zip\n");
    printf("   - Example: uploadf test.c sample.pdf ~/S1/folder1\n\n");
    
    printf("2. downlf filename1 [filename2]\n");
    printf("   - Download 1-2 files from the server\n");
    printf("   - Example: downlf ~/S1/folder1/test.c ~/S1/folder1/sample.pdf\n\n");
    
    printf("3. removef filename1 [filename2]\n");
    printf("   - Remove 1-2 files from the server\n");
    printf("   - Example: removef ~/S1/folder1/test.c\n\n");
    
    printf("4. downltar filetype\n");
    printf("   - Download tar file of specified type (.c, .txt, .pdf)\n");
    printf("   - Example: downltar .c\n\n");
    
    printf("5. dispfnames pathname\n");
    printf("   - Display filenames in the specified directory\n");
    printf("   - Example: dispfnames ~/S1/folder1\n\n");
    
    printf("6. help - Show this usage information\n");
    printf("7. exit/quit - Disconnect from server\n");
    printf("================================\n");
}
