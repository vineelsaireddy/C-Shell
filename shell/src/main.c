#include "shell.h"

char shell_home_dir[PATH_MAX];
char previous_dir[PATH_MAX];
volatile pid_t g_foreground_pid = 0;

//############## LLM Generated Code Begins ##############
// Handler for Ctrl-C (SIGINT)
void handle_sigint(int sig) {
    (void)sig;
    if (g_foreground_pid != 0) {
        // Send SIGINT to the entire process group of the foreground job.
        kill(-g_foreground_pid, SIGINT);
    }
    // Print a newline to make the prompt appear cleanly after the signal.
    write(STDOUT_FILENO, "\n", 1);
}

// Handler for Ctrl-Z (SIGTSTP)
void handle_sigtstp(int sig) {
    (void)sig;
    if (g_foreground_pid != 0) {
        // Send SIGTSTP to the entire process group.
        kill(-g_foreground_pid, SIGTSTP);
    }
}
//############## LLM Generated Code Ends ################

// Set up the shell to ignore signals that should affect child processes
void setup_signal_handlers() {
    signal(SIGINT, SIG_IGN);
    signal(SIGTSTP, SIG_IGN);
    signal(SIGTTIN, SIG_IGN);
    signal(SIGTTOU, SIG_IGN);
}

// Initialize shell state on startup
void init_shell() {
    if (getcwd(shell_home_dir, sizeof(shell_home_dir)) == NULL) {
        perror("getcwd");
        exit(EXIT_FAILURE);
    }
    strcpy(previous_dir, "");
    load_history();
}

// Clean up before shell exits
void cleanup_shell() {
    save_history();
    // Kill any leftover background jobs
    const BackgroundJob* jobs = get_bg_jobs();
    int job_count = get_bg_job_count();
    for (int i = 0; i < job_count; i++) {
        kill(jobs[i].pid, SIGKILL);
    }
}

// Decides how to run command groups based on ';' and '&'
void dispatch_command_groups(Token* tokens, int token_count, const char* original_input) {
    int cmd_group_start = 0;
    for (int i = 0; i <= token_count; i++) {
        // Find the end of a command group
        if (i == token_count || tokens[i].type == TOKEN_SEMICOLON || tokens[i].type == TOKEN_AMPERSAND) {
            int group_token_count = i - cmd_group_start;
            if (group_token_count > 0) {
                bool is_background = (i < token_count && tokens[i].type == TOKEN_AMPERSAND);

                // Builtins that change the shell itself (like hop, fg, bg) MUST run in the parent
                char* cmd_name = tokens[cmd_group_start].value;
                if (strcmp(cmd_name, "hop") == 0) {
                    execute_hop(&tokens[cmd_group_start], group_token_count);
                } else if (strcmp(cmd_name, "fg") == 0) {
                    execute_fg((char**)&tokens[cmd_group_start + 1].value, group_token_count - 1);
                } else if (strcmp(cmd_name, "bg") == 0) {
                    execute_bg((char**)&tokens[cmd_group_start + 1].value, group_token_count - 1);
                } else {
                    // All other commands can be forked
                    execute_command_group(&tokens[cmd_group_start], group_token_count, is_background, original_input);
                }
            }
            cmd_group_start = i + 1; // Move to the start of the next group
        }
    }
}

int main() {
    setup_signal_handlers();
    init_shell();

    while (1) {
        
        display_prompt();

        char* input = read_input();
        if (input == NULL) { // Ctrl+D was pressed
            printf("logout\n");
            cleanup_shell();
            break;
        }
        reap_background_jobs(); // Check for finished bg jobs
        char input_copy[MAX_INPUT_SIZE];
        strncpy(input_copy, input, MAX_INPUT_SIZE - 1);
        input_copy[MAX_INPUT_SIZE - 1] = '\0';
        
        if (strlen(input_copy) > 0) {
            if (parse_command(input_copy)) {
                Token* tokens = get_tokens();
                int token_count = get_token_count();
                if (token_count > 0) {
                    add_to_log(input);
                    dispatch_command_groups(tokens, token_count, input);
                }
            } else {
                fprintf(stderr, "Invalid Syntax!\n");
            }
        }
        free(input); // getline allocates memory, so we must free it
    }

    return 0;
}


