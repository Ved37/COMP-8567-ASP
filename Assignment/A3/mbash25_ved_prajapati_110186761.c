#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <ctype.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <signal.h>
#include <stdbool.h>

// Global variable to control the main loop
int run_status = 1;       // 1 = running, 0 = exit
char *sp_char = NULL;     // Store special character/sequence
int bg_process_count = 0; // Track background processes (max 4)

// Signal handler for SIGCHLD to reap zombie processes
void sigchld_handler(int sig)
{
    while (waitpid(-1, NULL, WNOHANG) > 0)
    { // Reap all available zombie processes
        if (bg_process_count > 0)
            bg_process_count--; // Decrement when a background process terminates
    }
}

// Helper function to check if a file exists and is regular
bool is_a_file(const char *file_name)
{
    struct stat file_stat;              // Structure to hold file information
    int fd = open(file_name, O_RDONLY); // Try to open file for reading
    if (fd == -1)
        return false; // File doesn't exist or can't be opened
    if (fstat(fd, &file_stat) == -1)
    {
        close(fd);
        return false;
    } // Get file stats
    close(fd);                         // Close file descriptor
    return S_ISREG(file_stat.st_mode); // Check if it's a regular file
}

// Helper function to free args array and set pointers to NULL
void free_args(char **args)
{
    for (int i = 0; args[i] != NULL; i++)
    {                   // Iterate through all arguments
        free(args[i]);  // Free each string
        args[i] = NULL; // Set pointer to NULL
    }
}

// Validate argument count (1 to 5 as per Rule 3)
bool check_count(char **args, int start_from, int end_to, char *skip[], bool is_piping)
{
    int count = 0; // Initialize argument counter
    for (int i = 0; args[i] != NULL; i++)
    {                             // Iterate through all arguments
        bool should_skip = false; // Flag to skip certain arguments
        if (skip != NULL)
        { // If skip array is provided
            for (int j = 0; skip[j] != NULL; j++)
            { // Check each skip pattern
                if (strcmp(args[i], skip[j]) == 0)
                {                       // If argument matches skip pattern
                    should_skip = true; // Mark to skip this argument
                    break;
                }
            }
        }
        if (is_piping && (strcmp(args[i], "|") == 0 || strcmp(args[i], "~") == 0))
        { // Stop at pipe operators
            break;
        }
        if (!should_skip)
            count++; // Increment count if not skipped
    }
    return (count >= start_from && count <= end_to); // Check if count is within range
}

// Count words in text files (# operator)
void count_words_hash(char **args)
{
    if (!check_count(args, 1, 5, NULL, false))
    { // Validate argument count
        fprintf(stderr, "Error: 1 to 4 files allowed\n");
        return;
    }
    for (int i = 1; args[i] != NULL; i++)
    { // Skip first argument (which is #)
        if (!is_a_file(args[i]))
        { // Check if file exists and is regular
            fprintf(stderr, "%s is not a valid file\n", args[i]);
            continue;
        }
        FILE *file = fopen(args[i], "r"); // Open file for reading
        if (!file)
        { // Check if file opened successfully
            fprintf(stderr, "Cannot open file %s\n", args[i]);
            continue;
        }
        int word_count = 0;   // Initialize word counter
        bool in_word = false; // Flag to track if we're inside a word
        int ch;               // Character variable
        while ((ch = fgetc(file)) != EOF)
        { // Read character by character
            if (isspace(ch))
            { // If character is whitespace
                if (in_word)
                {                    // If we were in a word
                    word_count++;    // Increment word count
                    in_word = false; // No longer in a word
                }
            }
            else
            {
                in_word = true; // We're now in a word
            }
        }
        if (in_word)
            word_count++;           // Count last word if file doesn't end with space
        fclose(file);               // Close the file
        printf("%d\n", word_count); // Print word count
    }
}

// Create background process (& operator)
void create_bg_process(char **args)
{
    if (bg_process_count >= 4)
    { // Check background process limit
        fprintf(stderr, "Maximum 4 background processes allowed\n");
        return;
    }
    if (!check_count(args, 1, 5, (char *[]){"&", NULL}, false))
    { // Validate arguments
        fprintf(stderr, "Invalid arguments (1-5 required)\n");
        return;
    }

    char *new_args[6]; // Array to store command arguments
    int j = 0;         // Index for new_args
    for (int i = 0; args[i] != NULL && strcmp(args[i], "&") != 0; i++)
    {                                    // Copy args until &
        new_args[j++] = strdup(args[i]); // Duplicate argument string
    }
    new_args[j] = NULL; // Null terminate the array

    if (!new_args[0])
    { // Check if command is provided
        fprintf(stderr, "No command specified\n");
        free_args(new_args);
        return;
    }

    pid_t fork_pid = fork(); // Create child process
    if (fork_pid == 0)
    { // Child process
        // Child: detach from terminal
        /*if (setsid() == -1) {
            perror("Failed to create new session");
            free_args(new_args);
            exit(1);
        }*/

        // Redirect stdin, stdout, stderr to /dev/null
        int null_fd = open("/dev/null", O_RDWR); // Open /dev/null
        if (null_fd != -1)
        {                                 // If successfully opened
            dup2(null_fd, STDIN_FILENO);  // Redirect stdin
            dup2(null_fd, STDOUT_FILENO); // Redirect stdout
            dup2(null_fd, STDERR_FILENO); // Redirect stderr
            if (null_fd > 2)
                close(null_fd); // Close if not standard descriptor
        }

        // Resolve command path
        char *cmd = new_args[0]; // Get command name
        if (cmd[0] != '.' && access(cmd, X_OK) != 0)
        {                                // If not relative path and not executable
            char *path = getenv("PATH"); // Get PATH environment variable
            if (path)
            {                                       // If PATH exists
                char *copied_path = strdup(path);     // Make a copy of PATH
                char *dir = strtok(copied_path, ":"); // Tokenize by colon
                char full_path_here[256];                // Buffer for full path
                while (dir)
                {                                                              // For each directory in PATH
                    snprintf(full_path_here, sizeof(full_path_here), "%s/%s", dir, cmd); // Build full path
                    if (access(full_path_here, X_OK) == 0)
                    {                                    // If executable found
                        new_args[0] = strdup(full_path_here); // Update command path
                        free(cmd);                       // Free old command string
                        break;
                    }
                    dir = strtok(NULL, ":"); // Get next directory
                }
                free(copied_path); // Free PATH copy
            }
        }

        execvp(new_args[0], new_args); // Execute the command
        exit(1);                       // If exec fails
    }
    else if (fork_pid > 0)
    {                               // Parent process
        bg_process_count++;         // Increment background process count
        printf("[%d]\n", fork_pid); // Print process ID
    }
    else
    {
        perror("Fork failed"); // Fork error
    }

    free_args(new_args); // Free argument array
}

// Handle piping (| operator)
void piping_function(char **args)
{
    int pipe_positions[5] = {-1}; // Array to store pipe positions
    int pipe_count = 0;           // Number of pipes found
    for (int i = 0; args[i] != NULL && pipe_count < 4; i++)
    { // Find all pipe positions
        if (strcmp(args[i], "|") == 0)
        {                                     // If pipe operator found
            pipe_positions[pipe_count++] = i; // Store position
        }
    }
    if (pipe_count == 0)
    { // No pipes found
        fprintf(stderr, "No pipe found\n");
        return;
    }
    int pipes[4][2]; // Array to store pipe file descriptors
    for (int i = 0; i < pipe_count; i++)
    { // Create all pipes
        if (pipe(pipes[i]) == -1)
        { // Create pipe
            perror("Pipe creation failed");
            return;
        }
    }
    int start = 0; // Start position for current command
    for (int cmd = 0; cmd <= pipe_count; cmd++)
    {                                                             // Process each command segment
        int end = (cmd == pipe_count) ? -1 : pipe_positions[cmd]; // End position
        char *cmd_args[6];                                        // Command arguments
        int j = 0;                                                // Index for cmd_args
        for (int i = start; args[i] != NULL && (end == -1 || i < end); i++)
        {                                    // Copy arguments
            cmd_args[j++] = strdup(args[i]); // Duplicate argument
        }
        cmd_args[j] = NULL; // Null terminate
        if (!cmd_args[0] || !check_count(cmd_args, 1, 5, NULL, false))
        { // Validate command
            fprintf(stderr, "Invalid command segment: %s\n", cmd_args[0] ? cmd_args[0] : "");
            free_args(cmd_args);
            for (int i = 0; i < pipe_count; i++)
            { // Close all pipes
                close(pipes[i][0]);
                close(pipes[i][1]);
            }
            return;
        }
        pid_t fork_pid = fork(); // Create child process
        if (fork_pid == 0)
        { // Child process
            if (cmd > 0)
                dup2(pipes[cmd - 1][0], STDIN_FILENO); // Redirect input from previous pipe
            if (cmd < pipe_count)
                dup2(pipes[cmd][1], STDOUT_FILENO); // Redirect output to next pipe
            for (int i = 0; i < pipe_count; i++)
            { // Close all pipe descriptors
                close(pipes[i][0]);
                close(pipes[i][1]);
            }
            execvp(cmd_args[0], cmd_args); // Execute command
            fprintf(stderr, "Command failed: %s\n", cmd_args[0]);
            free_args(cmd_args);
            exit(1);
        }
        else if (fork_pid < 0)
        { // Fork failed
            perror("Fork failed");
            free_args(cmd_args);
            return;
        }
        free_args(cmd_args); // Free command arguments
        start = end + 1;     // Move to next command segment
    }
    for (int i = 0; i < pipe_count; i++)
    { // Close all pipes in parent
        close(pipes[i][0]);
        close(pipes[i][1]);
    }
    for (int i = 0; i <= pipe_count; i++)
    { // Wait for all children
        wait(NULL);
    }
}

// Handle reverse piping (~ operator)
void reverse_piping_function(char **args)
{
    int segment_starts[5] = {0}; // Array to store segment start positions
    int segment_count = 1;       // At least one segment

    for (int i = 0; args[i] != NULL && segment_count < 5; i++)
    { // Find all ~ operators
        if (strcmp(args[i], "~") == 0)
        {                                            // If reverse pipe operator found
            args[i] = NULL;                          // split here
            segment_starts[segment_count++] = i + 1; // Store next segment start
        }
    }

    int pipes[4][2]; // Pipe file descriptors
    for (int i = 0; i < segment_count - 1; i++)
    { // Create pipes
        if (pipe(pipes[i]) == -1)
        { // Create pipe
            perror("pipe failed");
            return;
        }
    }

    pid_t pids[5]; // Array to store process IDs

    for (int i = segment_count - 1; i >= 0; i--)
    {                      // Process segments in reverse order
        char *cmd_args[6]; // Command arguments
        int j = 0;         // Index for cmd_args
        for (int k = segment_starts[i]; args[k] != NULL && j < 5; k++)
        {                                    // Copy arguments
            cmd_args[j++] = strdup(args[k]); // Duplicate argument
        }
        cmd_args[j] = NULL; // Null terminate

        if (!cmd_args[0] || !check_count(cmd_args, 1, 5, NULL, false))
        { // Validate command
            fprintf(stderr, "Invalid command segment: %s\n", cmd_args[0] ? cmd_args[0] : "");
            free_args(cmd_args);
            for (int p = 0; p < segment_count - 1; p++)
            { // Close all pipes
                close(pipes[p][0]);
                close(pipes[p][1]);
            }
            return;
        }

        pids[i] = fork(); // Create child process
        if (pids[i] == 0)
        { // Child process
            // child
            if (i < segment_count - 1)
                dup2(pipes[i][0], STDIN_FILENO); // Redirect input
            if (i > 0)
                dup2(pipes[i - 1][1], STDOUT_FILENO); // Redirect output

            for (int p = 0; p < segment_count - 1; p++)
            { // Close all pipes
                close(pipes[p][0]);
                close(pipes[p][1]);
            }

            execvp(cmd_args[0], cmd_args); // Execute command
            fprintf(stderr, "Command failed: %s\n", cmd_args[0]);
            free_args(cmd_args);
            exit(1);
        }
        else if (pids[i] < 0)
        { // Fork failed
            perror("Fork failed");
        }

        free_args(cmd_args); // Free command arguments
    }

    for (int p = 0; p < segment_count - 1; p++)
    { // Close all pipes in parent
        close(pipes[p][0]);
        close(pipes[p][1]);
    }

    for (int i = 0; i < segment_count; i++)
    { // Wait for all children
        waitpid(pids[i], NULL, 0);
    }
}

// Handle bidirectional append (+ operator)
void concat_two_files(char **args)
{
    char *skip_char[] = {"+", NULL}; // Characters to skip in count
    if (!check_count(args, 2, 2, skip_char, false))
    { // Validate exactly 2 files
        fprintf(stderr, "Exactly two .txt files required\n");
        return;
    }
    if (!is_a_file(args[0]) || !is_a_file(args[2]))
    { // Check if both files exist
        fprintf(stderr, "Invalid or non-existent files\n");
        return;
    }
    char buff1[4096], buff2[4096]; // Buffers for file contents
    FILE *f1 = fopen(args[0], "r"); // Open first file for reading
    FILE *f2 = fopen(args[2], "r"); // Open second file for reading
    if (!f1 || !f2)
    { // Check if files opened successfully
        fprintf(stderr, "Cannot open files\n");
        if (f1)
            fclose(f1);
        if (f2)
            fclose(f2);
        return;
    }
    size_t size1 = fread(buff1, 1, sizeof(buff1) - 1, f1); // Read f1 content
    size_t size2 = fread(buff2, 1, sizeof(buff2) - 1, f2); // Read f2 content
    buff1[size1] = '\0';                                        // Null terminate buff1
    buff2[size2] = '\0';                                        // Null terminate buff2
    fclose(f1);                                                // Close f1
    fclose(f2);                                                // Close f2
    f1 = fopen(args[0], "a");                                  // Open f1 for appending
    f2 = fopen(args[2], "a");                                  // Open f2 for appending
    if (!f1 || !f2)
    { // Check if files opened for appending
        fprintf(stderr, "Cannot open files for appending\n");
        if (f1)
            fclose(f1);
        if (f2)
            fclose(f2);
        return;
    }
    fwrite(buff2, 1, size2, f1); // Append f2 content to f1
    fwrite(buff1, 1, size1, f2); // Append f1 content to f2
    fclose(f1);                    // Close f1
    fclose(f2);                    // Close f2
}

// Handle file concatenation (++ operator)
void multiple_file_concatenation(char **args)
{
    char *skip_char[] = {"++", NULL}; // Characters to skip in count
    int count = 0;
    for (int i = 0; args[i] != NULL; i++) {
        if (strcmp(args[i], "++") != 0) count++;
    }
    if (count < 1 || count > 5) {
        fprintf(stderr, "1 to 5 .txt files allowed\n");
        return;
    }
    for (int i = 0; args[i] != NULL; i++)
    { // Process each argument
        if (strcmp(args[i], "++") == 0)
            continue; // Skip the ++ operator
        if (!is_a_file(args[i]))
        { // Check if file exists
            fprintf(stderr, "%s is not a valid file\n", args[i]);
            continue;
        }
        FILE *file = fopen(args[i], "r"); // Open file for reading
        if (!file)
        { // Check if file opened successfully
            fprintf(stderr, "Cannot open file %s\n", args[i]);
            continue;
        }
        char buffer[1024]; // Buffer for file content
        size_t bytes;      // Number of bytes read
        while ((bytes = fread(buffer, 1, sizeof(buffer) - 1, file)) > 0)
        {                         // Read file content
            buffer[bytes] = '\0'; // Null terminate buffer
            printf("%s", buffer); // Print buffer content
        }
        fclose(file); // Close the file
    }
}

// Handle output redirection (> operator)
void out_redirect_function(char **args)
{
    int redirect_pos = -1; // Position of redirection operator
    for (int i = 0; args[i] != NULL; i++)
    { // Find redirection operator
        if (strcmp(args[i], ">") == 0)
        {                     // If > operator found
            redirect_pos = i; // Store position
            break;
        }
    }
    if (redirect_pos == -1 || args[redirect_pos + 1] == NULL)
    { // Validate redirection
        fprintf(stderr, "Invalid output redirection\n");
        return;
    }
    char *cmd_args[6]; // Command arguments
    int j = 0;         // Index for cmd_args
    for (int i = 0; i < redirect_pos; i++)
    {                                    // Copy arguments before >
        cmd_args[j++] = strdup(args[i]); // Duplicate argument
    }
    cmd_args[j] = NULL; // Null terminate
    if (!check_count(cmd_args, 1, 5, NULL, false))
    { // Validate command
        fprintf(stderr, "Invalid command for output redirection\n");
        free_args(cmd_args);
        return;
    }
    pid_t fork_pid = fork(); // Create child process
    if (fork_pid == 0)
    {                                                                              // Child process
        int fd = open(args[redirect_pos + 1], O_WRONLY | O_CREAT | O_TRUNC, 0644); // Open output file
        if (fd == -1)
        { // Check if file opened successfully
            perror("Failed to open output file");
            free_args(cmd_args);
            exit(1);
        }
        dup2(fd, STDOUT_FILENO);       // Redirect stdout to file
        close(fd);                     // Close file descriptor
        execvp(cmd_args[0], cmd_args); // Execute command
        fprintf(stderr, "Command failed: %s\n", cmd_args[0]);
        free_args(cmd_args);
        exit(1);
    }
    else if (fork_pid > 0)
    {               // Parent process
        wait(NULL); // Wait for child to complete
    }
    else
    {
        perror("Fork failed"); // Fork error
    }
    free_args(cmd_args); // Free command arguments
}

// Handle input redirection (< operator)
void inp_redirect_function(char **args)
{
    int redirect_pos = -1; // Position of redirection operator
    for (int i = 0; args[i] != NULL; i++)
    { // Find redirection operator
        if (strcmp(args[i], "<") == 0)
        {                     // If < operator found
            redirect_pos = i; // Store position
            break;
        }
    }
    if (redirect_pos == -1 || args[redirect_pos + 1] == NULL)
    { // Validate redirection
        fprintf(stderr, "Invalid input redirection\n");
        return;
    }
    char *cmd_args[6]; // Command arguments
    int j = 0;         // Index for cmd_args
    for (int i = 0; i < redirect_pos; i++)
    {                                    // Copy arguments before <
        cmd_args[j++] = strdup(args[i]); // Duplicate argument
    }
    cmd_args[j] = NULL; // Null terminate
    if (!check_count(cmd_args, 1, 5, NULL, false))
    { // Validate command
        fprintf(stderr, "Invalid command for input redirection\n");
        free_args(cmd_args);
        return;
    }
    pid_t fork_pid = fork(); // Create child process
    if (fork_pid == 0)
    {                                                    // Child process
        int fd = open(args[redirect_pos + 1], O_RDONLY); // Open input file
        if (fd == -1)
        { // Check if file opened successfully
            perror("Failed to open input file");
            free_args(cmd_args);
            exit(1);
        }
        dup2(fd, STDIN_FILENO);        // Redirect stdin from file
        close(fd);                     // Close file descriptor
        execvp(cmd_args[0], cmd_args); // Execute command
        fprintf(stderr, "Command failed: %s\n", cmd_args[0]);
        free_args(cmd_args);
        exit(1);
    }
    else if (fork_pid > 0)
    {               // Parent process
        wait(NULL); // Wait for child to complete
    }
    else
    {
        perror("Fork failed"); // Fork error
    }
    free_args(cmd_args); // Free command arguments
}

// Handle append redirection (>> operator)
void out_redirect_append_function(char **args)
{
    int redirect_pos = -1; // Position of redirection operator
    for (int i = 0; args[i] != NULL; i++)
    { // Find redirection operator
        if (strcmp(args[i], ">>") == 0)
        {                     // If >> operator found
            redirect_pos = i; // Store position
            break;
        }
    }
    if (redirect_pos == -1 || args[redirect_pos + 1] == NULL)
    { // Validate redirection
        fprintf(stderr, "Invalid append redirection\n");
        return;
    }
    char *cmd_args[6]; // Command arguments
    int j = 0;         // Index for cmd_args
    for (int i = 0; i < redirect_pos; i++)
    {                                    // Copy arguments before >>
        cmd_args[j++] = strdup(args[i]); // Duplicate argument
    }
    cmd_args[j] = NULL; // Null terminate
    if (!check_count(cmd_args, 1, 5, NULL, false))
    { // Validate command
        fprintf(stderr, "Invalid command for append redirection\n");
        free_args(cmd_args);
        return;
    }
    pid_t fork_pid = fork(); // Create child process
    if (fork_pid == 0)
    {                                                                               // Child process
        int fd = open(args[redirect_pos + 1], O_WRONLY | O_CREAT | O_APPEND, 0644); // Open file for appending
        if (fd == -1)
        { // Check if file opened successfully
            perror("Failed to open append file");
            free_args(cmd_args);
            exit(1);
        }
        dup2(fd, STDOUT_FILENO);       // Redirect stdout to file
        close(fd);                     // Close file descriptor
        execvp(cmd_args[0], cmd_args); // Execute command
        fprintf(stderr, "Command failed: %s\n", cmd_args[0]);
        free_args(cmd_args);
        exit(1);
    }
    else if (fork_pid > 0)
    {               // Parent process
        wait(NULL); // Wait for child to complete
    }
    else
    {
        perror("Fork failed"); // Fork error
    }
    free_args(cmd_args); // Free command arguments
}

// Handle sequential execution (; operator)
void sequential_exec_function(char **args)
{
    int semi_positions[5] = {-1}; // Array to store semicolon positions
    int semi_count = 0;           // Number of semicolons found
    for (int i = 0; args[i] != NULL && semi_count < 4; i++)
    { // Find all semicolons
        if (strcmp(args[i], ";") == 0)
        {                                     // If semicolon found
            semi_positions[semi_count++] = i; // Store position
        }
    }
    if (semi_count == 0)
    { // No semicolons found
        fprintf(stderr, "No semicolon found\n");
        return;
    }
    int start = 0; // Start position for current command
    for (int i = 0; i <= semi_count; i++)
    {                                                         // Process each command segment
        int end = (i == semi_count) ? -1 : semi_positions[i]; // End position
        char *cmd_args[6];                                    // Command arguments
        int j = 0;                                            // Index for cmd_args
        for (int k = start; args[k] != NULL && (end == -1 || k < end); k++)
        {                                    // Copy arguments
            cmd_args[j++] = strdup(args[k]); // Duplicate argument
        }
        cmd_args[j] = NULL; // Null terminate
        if (cmd_args[0] && check_count(cmd_args, 1, 5, NULL, false))
        {                            // Validate command
            pid_t fork_pid = fork(); // Create child process
            if (fork_pid == 0)
            {                                  // Child process
                execvp(cmd_args[0], cmd_args); // Execute command
                fprintf(stderr, "Command failed: %s\n", cmd_args[0]);
                free_args(cmd_args);
                exit(1);
            }
            else if (fork_pid > 0)
            {               // Parent process
                wait(NULL); // Wait for child to complete
            }
            else
            {
                perror("Fork failed"); // Fork error
            }
        }
        else
        {
            fprintf(stderr, "Invalid command segment\n");
        }
        free_args(cmd_args); // Free command arguments
        start = end + 1;     // Move to next command segment
    }
}

// Handle conditional AND (&& operator)
void conditional_and_function(char **args)
{
    int and_positions[5] = {-1}; // Array to store && positions
    int and_count = 0;           // Number of && operators found
    for (int i = 0; args[i] != NULL && and_count < 4; i++)
    { // Find all && operators
        if (strcmp(args[i], "&&") == 0)
        {                                   // If && operator found
            and_positions[and_count++] = i; // Store position
        }
    }
    if (and_count == 0)
    { // No && operators found
        fprintf(stderr, "No && found\n");
        return;
    }
    int start = 0;       // Start position for current command
    bool success = true; // Flag to track command success
    for (int cmd = 0; cmd <= and_count && success; cmd++)
    {                                                           // Process commands while successful
        int end = (cmd == and_count) ? -1 : and_positions[cmd]; // End position
        char *cmd_args[6];                                      // Command arguments
        int j = 0;                                              // Index for cmd_args
        for (int i = start; args[i] != NULL && (end == -1 || i < end); i++)
        {                                    // Copy arguments
            cmd_args[j++] = strdup(args[i]); // Duplicate argument
        }
        cmd_args[j] = NULL; // Null terminate
        if (!check_count(cmd_args, 1, 5, NULL, false))
        { // Validate command
            fprintf(stderr, "Invalid command segment\n");
            free_args(cmd_args);
            return;
        }
        pid_t fork_pid = fork(); // Create child process
        int stat_here;              // Process exit stat_here
        if (fork_pid == 0)
        {                                  // Child process
            execvp(cmd_args[0], cmd_args); // Execute command
            fprintf(stderr, "Command failed: %s\n", cmd_args[0]);
            free_args(cmd_args);
            exit(1);
        }
        else if (fork_pid > 0)
        {                                                            // Parent process
            waitpid(fork_pid, &stat_here, 0);                           // Wait for child and get stat_here
            success = WIFEXITED(stat_here) && WEXITSTATUS(stat_here) == 0; // Check if command succeeded
        }
        else
        {
            perror("Fork failed"); // Fork error
            free_args(cmd_args);
            return;
        }
        free_args(cmd_args); // Free command arguments
        start = end + 1;     // Move to next command segment
    }
}

// Handle conditional OR (|| operator)
void conditional_or_function(char **args)
{
    int or_positions[5] = {-1}; // Array to store || positions
    int or_count = 0;           // Number of || operators found
    for (int i = 0; args[i] != NULL && or_count < 4; i++)
    { // Find all || operators
        if (strcmp(args[i], "||") == 0)
        {                                 // If || operator found
            or_positions[or_count++] = i; // Store position
        }
    }
    if (or_count == 0)
    { // No || operators found
        fprintf(stderr, "No || found\n");
        return;
    }
    int start = 0;        // Start position for current command
    bool success = false; // Flag to track command success
    for (int cmd = 0; cmd <= or_count && !success; cmd++)
    {                                                                       // Process commands until one succeeds
        int end = (cmd == or_count) ? -1 : or_positions[cmd];               // End position
        char *cmd_args[6];                                                  // Command arguments
        int j = 0;                                                          // Index for cmd_args
        for (int i = start; args[i] != NULL && (end == -1 || i < end); i++) // Copy arguments from start to end position
        {
            cmd_args[j++] = strdup(args[i]); // Duplicate each argument string
        }
        cmd_args[j] = NULL;                            // Null-terminate the command arguments array
        if (!check_count(cmd_args, 1, 5, NULL, false)) // Validate argument count is between 1-5
        {
            fprintf(stderr, "Invalid command segment\n"); // Print error for invalid segment
            free_args(cmd_args);                          // Free allocated memory before returning
            return;
        }
        pid_t fork_pid = fork(); // Create new process for command execution
        int stat_here;              // Variable to store child process exit stat_here
        if (fork_pid == 0)       // Child process execution block
        {
            execvp(cmd_args[0], cmd_args);                        // Execute command with system PATH lookup
            fprintf(stderr, "Command failed: %s\n", cmd_args[0]); // Print error if exec fails
            free_args(cmd_args);                                  // Clean up memory in child process
            exit(1);                                              // Exit child process with error code
        }
        else if (fork_pid > 0) // Parent process waiting block
        {
            waitpid(fork_pid, &stat_here, 0);                           // Wait for specific child process to complete
            success = WIFEXITED(stat_here) && WEXITSTATUS(stat_here) == 0; // Check if command succeeded
        }
        else // Fork failure handling
        {
            perror("Fork failed"); // Print system error message
            free_args(cmd_args);   // Clean up allocated memory
            return;
        }
        free_args(cmd_args); // Free command arguments after execution
        start = end + 1;     // Move to next command segment
    }
}

// Parse input into arguments and handle multiple pipes or background processes
void split_inp(char *inp, char **args) {
    int w = 0; // argument index
    char *token = strtok(inp, " \t\n"); // tokenize input by space, tab, newline
    
    while (token != NULL && w < 63) {
        // If token is a known special operator, add as is
        if (strcmp(token, ">>") == 0 || strcmp(token, "++") == 0 ||
            strcmp(token, "&&") == 0 || strcmp(token, "||") == 0 ||
            strcmp(token, "~") == 0 || strcmp(token, "|") == 0 ||
            strcmp(token, "&") == 0 || strcmp(token, ">") == 0 ||
            strcmp(token, "<") == 0 || strcmp(token, ";") == 0 ||
            strcmp(token, "#") == 0 || strcmp(token, "+") == 0) {
            args[w++] = strdup(token); // add token directly
        } else {
            // Check if token contains special characters
            char *p = token;
            bool found_special = false;
            
            while (*p && !found_special) {
                // Check for 2-character operators first (important for >> vs >)
                if (strncmp(p, "++", 2) == 0 || strncmp(p, ">>", 2) == 0 ||
                    strncmp(p, "&&", 2) == 0 || strncmp(p, "||", 2) == 0) {
                    
                    // Add part before operator (if any)
                    if (p > token) {
                        char *before = strndup(token, p - token);
                        args[w++] = before;
                    }
                    
                    // Add the 2-character operator
                    args[w++] = strndup(p, 2);
                    
                    // Add part after operator (if any)
                    if (*(p + 2)) {
                        args[w++] = strdup(p + 2);
                    }
                    
                    found_special = true;
                    break;
                    
                } else if (*p == '&' || *p == '|' || *p == '~' || *p == '>' ||
                           *p == '<' || *p == ';' || *p == '#' || *p == '+') {
                    
                    // Add part before operator (if any)
                    if (p > token) {
                        char *before = strndup(token, p - token);
                        args[w++] = before;
                    }
                    
                    // Add the 1-character operator
                    args[w++] = strndup(p, 1);
                    
                    // Add part after operator (if any)
                    if (*(p + 1)) {
                        args[w++] = strdup(p + 1);
                    }
                    
                    found_special = true;
                    break;
                }
                p++;
            }
            
            // If no special character found, add the whole token
            if (!found_special) {
                args[w++] = strdup(token);
            }
        }
        token = strtok(NULL, " \t\n"); // next token
    }
    
    args[w] = NULL; // terminate argument list
    
    // Free and reset any previously detected special character
    if (sp_char != NULL) {
        free(sp_char);
        sp_char = NULL;
    }
    
    // Find and store the first special character in the args for dispatch
    for (int i = 0; args[i] != NULL; i++) {
        if (strcmp(args[i], "&") == 0 || strcmp(args[i], "|") == 0 ||
            strcmp(args[i], "~") == 0 || strcmp(args[i], "+") == 0 ||
            strcmp(args[i], "<") == 0 || strcmp(args[i], ">") == 0 ||
            strcmp(args[i], ";") == 0 || strcmp(args[i], "#") == 0 ||
            strcmp(args[i], "++") == 0 || strcmp(args[i], ">>") == 0 ||
            strcmp(args[i], "&&") == 0 || strcmp(args[i], "||") == 0) {
            sp_char = strdup(args[i]); // store first special character found
            break;
        }
    }
}

// Execute command based on special characters
void execute_command(char **args)
{
    if (!args[0]) // Return if no command provided
        return;
    if (strcmp(args[0], "killterm") == 0) // Check for shell termination command
    {
        run_status = 0; // Set global flag to stop shell loop
        return;
    }

    // Handle multiple background processes
    if (sp_char && strcmp(sp_char, "&") == 0) // Check if background execution requested
    {
        int and_positions[5] = {-1};                           // Array to store positions of '&' operators
        int and_count = 0;                                     // Counter for number of '&' operators found
        for (int i = 0; args[i] != NULL && and_count < 4; i++) // Find all '&' positions in args
        {
            if (strcmp(args[i], "&") == 0) // Check if current arg is '&'
            {
                and_positions[and_count++] = i; // Store position and increment counter
            }
        }
        int start = 0;                             // Starting position for current command segment
        for (int cmd = 0; cmd <= and_count; cmd++) // Process each command segment
        {
            int end = (cmd == and_count) ? -1 : and_positions[cmd];             // Calculate end position of current segment
            char *cmd_args[6];                                                  // Array to hold arguments for current command
            int j = 0;                                                          // Index for building cmd_args array
            for (int i = start; args[i] != NULL && (end == -1 || i < end); i++) // Copy arguments for current segment
            {
                cmd_args[j++] = strdup(args[i]); // Duplicate each argument string
            }
            cmd_args[j] = NULL; // Null-terminate the command arguments
            if (cmd_args[0])    // Execute command if arguments exist
            {
                create_bg_process(cmd_args); // Create background process for command
            }
            free_args(cmd_args); // Free allocated memory for command arguments
            start = end + 1;     // Move to next command segment
        }
        return;
    }

    // Handle other special characters
    if (!sp_char && !check_count(args, 1, 5, NULL, false)) // Validate argument count for regular commands
    {
        fprintf(stderr, "Invalid number of arguments (1-5 required)\n"); // Print error for invalid count
        return;
    }
    if (sp_char) // Route to appropriate handler based on special character
    {
        if (strcmp(sp_char, "|") == 0) // Handle pipe operator
        {
            piping_function(args);
        }
        else if (strcmp(sp_char, "~") == 0) // Handle reverse pipe operator
        {
            reverse_piping_function(args);
        }
        else if (strcmp(sp_char, "+") == 0) // Handle bidirectional append operator
        {
            concat_two_files(args);
        }
        else if (strcmp(sp_char, "<") == 0) // Handle input redirection
        {
            inp_redirect_function(args);
        }
        else if (strcmp(sp_char, ">") == 0) // Handle output redirection
        {
            out_redirect_function(args);
        }
        else if (strcmp(sp_char, ">>") == 0) // Handle append redirection
        {
            out_redirect_append_function(args);
        }
        else if (strcmp(sp_char, ";") == 0) // Handle sequential execution
        {
            sequential_exec_function(args);
        }
        else if (strcmp(sp_char, "#") == 0) // Handle word counting with hash
        {
            count_words_hash(args);
        }
        else if (strcmp(sp_char, "++") == 0) // Handle concatenation operator
        {
            multiple_file_concatenation(args);
        }
        else if (strcmp(sp_char, "&&") == 0) // Handle conditional AND operator
        {
            conditional_and_function(args);
        }
        else if (strcmp(sp_char, "||") == 0) // Handle conditional OR operator
        {
            conditional_or_function(args);
        }
        else // Handle unsupported special character combinations
        {
            fprintf(stderr, "Unsupported special character combination\n"); // Print error message
        }
        return;
    }

    // Handle regular commands
    pid_t fork_pid = fork(); // Create new process for command execution
    if (fork_pid == 0)       // Child process execution block
    {
        char *cmd = args[0];                         // Get command name from arguments
        if (cmd[0] != '.' && access(cmd, X_OK) != 0) // Check if command is not local and not executable
        {
            char *path = getenv("PATH"); // Get PATH environment variable
            if (path)                    // Search PATH directories if PATH exists
            {
                char *copied_path = strdup(path);     // Create copy of PATH for tokenization
                char *dir = strtok(copied_path, ":"); // Get first directory from PATH
                char full_path_here[256];                // Buffer for building full command path
                while (dir)                         // Search each directory in PATH
                {
                    snprintf(full_path_here, sizeof(full_path_here), "%s/%s", dir, cmd); // Build full path to command
                    if (access(full_path_here, X_OK) == 0)                          // Check if command is executable at this path
                    {
                        execv(full_path_here, args); // Execute command with full path
                    }
                    dir = strtok(NULL, ":"); // Get next directory from PATH
                }
                free(copied_path); // Free the PATH copy
            }
        }
        execvp(cmd, args);                            // Execute command using system PATH lookup
        fprintf(stderr, "Command failed: %s\n", cmd); // Print error if command execution fails
        free_args(args);                              // Clean up allocated memory
        exit(1);                                      // Exit child process with error code
    }
    else if (fork_pid > 0) // Parent process waiting block
    {
        wait(NULL); // Wait for child process to complete
    }
    else // Fork failure handling
    {
        perror("Fork failed"); // Print system error message
    }
}

// Main function
int main()
{
    // Set up SIGCHLD handler to prevent zombie processes
    struct sigaction sa;                     // Signal action structure
    sa.sa_handler = sigchld_handler;         // Set signal handler function
    sigemptyset(&sa.sa_mask);                // Initialize empty signal mask
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP; // Set flags for signal handling
    if (sigaction(SIGCHLD, &sa, NULL) == -1) // Install SIGCHLD handler
    {
        perror("Failed to set SIGCHLD handler"); // Error setting up signal handler
        return 1;
    }

    char inp[1024];          // Buffer for user input
    char *args[64] = {NULL}; // Array to store parsed arguments
    printf("mbash-user1> ");     // Print shell prompt
    fflush(stdout);          // Flush output buffer
    while (run_status)       // Main shell loop
    {
        if (fgets(inp, sizeof(inp), stdin) == NULL) // Read user input
        {
            break; // Exit loop if input fails
        }
        // Clear args array
        for (int i = 0; i < 64; i++) // Iterate through args array
        {
            if (args[i]) // Free existing argument if present
            {
                free(args[i]);  // Free allocated memory
                args[i] = NULL; // Set pointer to NULL
            }
        }
        split_inp(inp, args);  // Parse input into arguments
        execute_command(args); // Execute the parsed command
        free_args(args);       // Free all allocated arguments
        if (sp_char)           // Clean up special character if set
        {
            free(sp_char);  // Free special character memory
            sp_char = NULL; // Reset special character pointer
        }
        if (run_status) // Print prompt if shell is still running
        {
            printf("mbash-user1> "); // Print shell prompt
            fflush(stdout);      // Flush output buffer
        }
    }
    if (sp_char) // Final cleanup of special character
    {
        free(sp_char); // Free memory
    }
    printf("Goodbye! Thank You.\n"); // Exit message
    return 0;                                                            // Return success
}
