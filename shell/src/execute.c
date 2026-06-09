#include "shell.h"

// Runs one part of a pipeline (a single command with its args and redirections)
// This function is meant to be called from a child process.
// In execute.c, replace the entire first block of run_command_segment

static void run_command_segment(Token* tokens, int token_count) {
    if (token_count == 0) exit(EXIT_SUCCESS);

    int input_fd = STDIN_FILENO;  // Use FDs instead of char*
    int output_fd = STDOUT_FILENO; // Use FDs instead of char*

    char* clean_argv[token_count + 1];
    int clean_argc = 0;

    // Separate command/args from redirection info, opening files AS WE GO.
    for (int i = 0; i < token_count; i++) {
        if (tokens[i].type == TOKEN_REDIRECT_IN) {
            if (input_fd != STDIN_FILENO) close(input_fd); // Close previously opened input FD
            if (i + 1 < token_count) {
                input_fd = open(tokens[++i].value, O_RDONLY);
                if (input_fd == -1) { 
                    fprintf(stderr, "No such file or directory\n"); 
                    exit(EXIT_FAILURE); 
                }
            } else {
                fprintf(stderr, "Invalid Syntax!\n"); // Redirect without file
                exit(EXIT_FAILURE);
            }
        } else if (tokens[i].type == TOKEN_REDIRECT_OUT || tokens[i].type == TOKEN_REDIRECT_APPEND) {
            if (output_fd != STDOUT_FILENO) close(output_fd); // Close previously opened output FD
            if (i + 1 < token_count) {
                bool append_mode = (tokens[i].type == TOKEN_REDIRECT_APPEND);
                int flags = O_WRONLY | O_CREAT | (append_mode ? O_APPEND : O_TRUNC);
                output_fd = open(tokens[++i].value, flags, 0644);
                if (output_fd == -1) { 
                    fprintf(stderr, "Unable to create file for writing\n"); 
                    exit(EXIT_FAILURE); 
                }
            } else {
                fprintf(stderr, "Invalid Syntax!\n"); // Redirect without file
                exit(EXIT_FAILURE);
            }
        } else {
            clean_argv[clean_argc++] = tokens[i].value;
        }
    }
    clean_argv[clean_argc] = NULL; // Must be NULL-terminated for execv
    if (clean_argc == 0) exit(EXIT_SUCCESS);

    // Set up file redirection if needed (using the LAST FDs that remain open)
    if (input_fd != STDIN_FILENO) {
        dup2(input_fd, STDIN_FILENO);
        close(input_fd);
    }
    if (output_fd != STDOUT_FILENO) {
        dup2(output_fd, STDOUT_FILENO);
        close(output_fd);
    }

    // ... REST OF THE FUNCTION REMAINS THE SAME (starting from 'Check for builtins...')

     // Check for builtins that can run in a child (reveal, log, etc.)
    if (strcmp(clean_argv[0], "activities") == 0) { 
        execute_activities(clean_argv, clean_argc); 
        exit(EXIT_SUCCESS);
    }
    else if (strcmp(clean_argv[0], "ping") == 0) { 
        execute_ping(clean_argv, clean_argc); 
        exit(EXIT_SUCCESS);
    }
    else if (strcmp(clean_argv[0], "reveal") == 0) { 
        execute_reveal(clean_argv, clean_argc); 
        exit(EXIT_SUCCESS); 
    }
    else if (strcmp(clean_argv[0], "log") == 0) { 
        execute_log(clean_argv, clean_argc, ""); 
        exit(EXIT_SUCCESS); 
    }
    else if (strcmp(clean_argv[0], "hop") == 0) { 
        execute_hop((const Token*)tokens, token_count); 
        exit(EXIT_SUCCESS);
    }
    else {
        // Try to execute an external command
        if (strchr(clean_argv[0], '/')) { // It's a full or relative path
            execv(clean_argv[0], clean_argv);
        } else { // Search in common directories
            char command_path[PATH_MAX];
            snprintf(command_path, sizeof(command_path), "/bin/%s", clean_argv[0]);
            execv(command_path, clean_argv);
            snprintf(command_path, sizeof(command_path), "/usr/bin/%s", clean_argv[0]);
            execv(command_path, clean_argv);
        }
        // If execv returns, it means the command was not found
        fprintf(stderr, "Command not found!\n"); 
    }
    exit(EXIT_FAILURE);
}

// Sets up and executes a pipeline of commands
void execute_pipeline(Token* tokens, int token_count) {
    if (token_count == 0) return;

    // Find all the pipe '|' tokens to determine the number of commands.
    int pipe_indices[MAX_TOKENS]; int num_pipes = 0;
    pipe_indices[0] = -1; // Sentinel value for the start.
    for (int i = 0; i < token_count; i++) {
        if (tokens[i].type == TOKEN_PIPE) pipe_indices[++num_pipes] = i;
    }
    pipe_indices[num_pipes + 1] = token_count; // Sentinel value for the end.
    
    int num_commands = num_pipes + 1;
    pid_t pids[num_commands];
    int pipe_fds[num_pipes][2];

    // Create all necessary pipes.
    for (int i = 0; i < num_pipes; i++) { if (pipe(pipe_fds[i]) < 0) { perror("pipe"); return; } }

    // Fork a child for each command.
    for (int i = 0; i < num_commands; i++) {
        pids[i] = fork();
        if (pids[i] < 0) { perror("fork"); return; }
        if (pids[i] == 0) { // --- Child Process ---
            // Children should not ignore signals; they should use the default behavior.
            signal(SIGINT, SIG_DFL); signal(SIGTSTP, SIG_DFL);

            // Redirect stdin from the previous command's pipe (if not the first command).
            if (i > 0) dup2(pipe_fds[i-1][0], STDIN_FILENO);
            // Redirect stdout to the next command's pipe (if not the last command).
            if (i < num_pipes) dup2(pipe_fds[i][1], STDOUT_FILENO);
            
            // Close all pipe file descriptors in the child, as they are now duplicated.
            for (int j = 0; j < num_pipes; j++) { close(pipe_fds[j][0]); close(pipe_fds[j][1]); }
            
            int start_token = pipe_indices[i] + 1;
            int num_tokens_in_segment = pipe_indices[i + 1] - start_token;
            run_command_segment(&tokens[start_token], num_tokens_in_segment);
        }
    }
    
    // --- Parent Process ---
    // Close all pipe file descriptors in the parent to prevent hanging.
    for (int i = 0; i < num_pipes; i++) { close(pipe_fds[i][0]); close(pipe_fds[i][1]); }
    
    // Wait for all children in the pipeline to complete.
    for (int i = 0; i < num_commands; i++) {
        waitpid(pids[i], NULL, 0);
    }
}