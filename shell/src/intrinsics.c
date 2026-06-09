#include "shell.h"

// Static global array for command history and its state.
#define HISTORY_FILE ".cshell_history"
static char* history[HISTORY_SIZE];
static int history_count = 0;

/**
 * @brief Loads command history from a file in the user's home directory.
 */
void load_history() {
    char file_path[PATH_MAX];
    snprintf(file_path, sizeof(file_path), "%s/%s", getenv("HOME"), HISTORY_FILE);
    FILE *fp = fopen(file_path, "r");
    if (fp == NULL) return;
    char *line = NULL; size_t line_len = 0;
    while (getline(&line, &line_len, fp) != -1 && history_count < HISTORY_SIZE) {
        line[strcspn(line, "\n")] = 0; // Remove newline character
        history[history_count++] = strdup(line);
    }
    free(line); fclose(fp);
}

/**
 * @brief Saves the current session's command history to the history file.
 */
void save_history() {
    char file_path[PATH_MAX];
    snprintf(file_path, sizeof(file_path), "%s/%s", getenv("HOME"), HISTORY_FILE);
    FILE *fp = fopen(file_path, "w");
    if (fp == NULL) return;
    for (int i = 0; i < history_count; i++) fprintf(fp, "%s\n", history[i]);
    fclose(fp);
}

/**
 * @brief Adds a command to the in-memory history log.
 * Avoids adding 'log' commands or consecutive duplicates.
 * @param command The command string to add.
 */
void add_to_log(const char* command) {
    char temp_command[MAX_INPUT_SIZE];
    strncpy(temp_command, command, MAX_INPUT_SIZE - 1);
    temp_command[MAX_INPUT_SIZE - 1] = '\0';
    temp_command[strcspn(temp_command, "\n")] = 0; // Clean trailing newline

    if (strlen(temp_command) == 0) return;
    if (strncmp(temp_command, "log", 3) == 0 && (isspace(temp_command[3]) || temp_command[3] == '\0')) return;
    if (history_count > 0 && strcmp(history[history_count - 1], temp_command) == 0) return;

    if (history_count < HISTORY_SIZE) {
        history[history_count++] = strdup(temp_command);
    } else {
        free(history[0]);
        for (int i = 1; i < HISTORY_SIZE; i++) history[i - 1] = history[i];
        history[HISTORY_SIZE - 1] = strdup(temp_command);
    }
}

/**
 * @brief Built-in 'hop' command to change the current working directory.
 * @param tokens The tokens for the hop command, including arguments.
 * @param token_count The number of tokens.
 */
void execute_hop(const Token* tokens, int token_count) {
    char original_dir[PATH_MAX];
    if (getcwd(original_dir, sizeof(original_dir)) == NULL) {
        perror("hop: getcwd");
        return;
    }

    if (token_count == 1) { // hop with no arguments
        if (chdir(shell_home_dir) == 0) strcpy(previous_dir, original_dir);
        return;
    }

    for (int i = 1; i < token_count; i++) {
        char* arg = tokens[i].value;
        int res = -1;
        char current_dir_before_change[PATH_MAX];
        getcwd(current_dir_before_change, sizeof(current_dir_before_change));

        if (strcmp(arg, "~") == 0) res = chdir(shell_home_dir);
        else if (strcmp(arg, ".") == 0) res = 0; // Stays in the same directory
        else if (strcmp(arg, "..") == 0) res = chdir("..");
        else if (strcmp(arg, "-") == 0) {
            if (strlen(previous_dir) == 0) {
                fprintf(stderr, "hop: OLDPWD not set\n");
                return; // Stay in the current directory on error
            }
            res = chdir(previous_dir);
        } else res = chdir(arg);

        if (res != 0) {
            fprintf(stderr, "No such directory!\n");
            // If any hop fails, stop processing further arguments and revert.
            chdir(original_dir);
            return;
        }
        // Only update previous_dir if chdir was successful and not for '-'.
        if (strcmp(arg, "-") != 0) {
            strcpy(previous_dir, current_dir_before_change);
        }
    }
}

// Comparison function for qsort, for lexicographical sorting.
static int compare_strings(const void* a, const void* b) {
    return strcmp(*(const char**)a, *(const char**)b);
}

/**
 * @brief Built-in 'reveal' command to list directory contents.
 * @param argv Array of arguments.
 * @param argc Number of arguments.
 */
void execute_reveal(char** argv, int argc) {
    bool show_all = false, list_format = false; char* path_arg = NULL;
    for (int i = 1; i < argc; i++) {
        if (argv[i][0] == '-') {
            for (size_t j = 1; j < strlen(argv[i]); j++) {
                if (argv[i][j] == 'a') show_all = true;
                else if (argv[i][j] == 'l') list_format = true;
            }
        } else {
            if (path_arg != NULL) { fprintf(stderr, "reveal: Invalid Syntax!\n"); 
            exit(EXIT_FAILURE);}
            
            path_arg = argv[i];
        }
    }

    char target_path[PATH_MAX];
    if (path_arg == NULL) strcpy(target_path, ".");
    else if (strcmp(path_arg, "~") == 0) strcpy(target_path, shell_home_dir);
    else if (strcmp(path_arg, "-") == 0) {
        if (strlen(previous_dir) == 0) { fprintf(stderr, "No such directory!\n"); 
        exit(EXIT_FAILURE);}
        strcpy(target_path, previous_dir);
    } else strcpy(target_path, path_arg);

    DIR *dir = opendir(target_path);
    if (dir == NULL) { fprintf(stderr, "No such directory!\n");exit(EXIT_FAILURE); }

    char* entries[1024]; int count = 0; struct dirent *entry;
    while ((entry = readdir(dir)) != NULL && count < 1024) {
        if (!show_all && entry->d_name[0] == '.') continue;
        entries[count++] = strdup(entry->d_name);
    }
    closedir(dir);
    qsort(entries, count, sizeof(char*), compare_strings);

    for (int i = 0; i < count; i++) {
        printf("%s%s", entries[i], list_format ? "\n" : "  ");
    }
    if (!list_format && count > 0) printf("\n");

    for (int i = 0; i < count; i++) free(entries[i]);
}

/**
 * @brief Built-in 'log' command to view and execute command history.
 * @param argv Array of arguments.
 * @param argc Number of arguments.
 * @param original_input The original command string, for 'log execute'.
 */
void execute_log(char** argv, int argc, const char* original_input) {
    if (argc == 1) { // log
        for (int i = 0; i < history_count; i++) printf("%s\n", history[i]);
    } else if (argc == 2 && strcmp(argv[1], "purge") == 0) {
        for (int i = 0; i < history_count; i++) { free(history[i]); history[i] = NULL; }
        history_count = 0; save_history();
    } else if (argc == 3 && strcmp(argv[1], "execute") == 0) {
        char* endptr; long index_val = strtol(argv[2], &endptr, 10);
        if (*endptr != '\0' || index_val <= 0 || index_val > history_count) {
            fprintf(stderr, "log: invalid index\n"); return;
        }
        char* command_to_run = history[history_count - (int)index_val];
        
        char command_copy[MAX_INPUT_SIZE];
        strncpy(command_copy, command_to_run, MAX_INPUT_SIZE - 1);
        command_copy[MAX_INPUT_SIZE - 1] = '\0';

        if (parse_command(command_copy)) {
            Token* tokens = get_tokens();
            int token_count = get_token_count();
            if (token_count > 0) {
                // We re-dispatch here, but don't add the executed command to the log.
                dispatch_command_groups(tokens, token_count, original_input);
            }
        } else {
            fprintf(stderr, "Invalid Syntax!\n");
        }
    } else {
        fprintf(stderr, "log: Invalid syntax\n");
    }
}

static int compare_jobs_by_name(const void* a, const void* b) {
    return strcmp(((BackgroundJob*)a)->command_name, ((BackgroundJob*)b)->command_name);
}

/**
 * @brief Built-in 'activities' command to list background jobs.
 */
void execute_activities(char** argv, int argc) {
    (void)argv; if (argc > 1) { fprintf(stderr, "activities: command takes no arguments\n");exit(EXIT_FAILURE); }
    const BackgroundJob* jobs = get_bg_jobs();
    int job_count = get_bg_job_count();
    if (job_count == 0) return;

    BackgroundJob sorted_jobs[job_count];
    memcpy(sorted_jobs, jobs, job_count * sizeof(BackgroundJob));
    qsort(sorted_jobs, job_count, sizeof(BackgroundJob), compare_jobs_by_name);

    for (int i = 0; i < job_count; i++) {
        const char* state_str = (sorted_jobs[i].state == RUNNING) ? "Running" : "Stopped";
        printf("[%d] : %s - %s\n", sorted_jobs[i].pid, sorted_jobs[i].command_name, state_str);
    }
}

/**
 * @brief Built-in 'ping' command to send a signal to a process.
 */
void execute_ping(char** argv, int argc) {
    if (argc != 3) { fprintf(stderr, "ping: Invalid syntax!\n"); exit(EXIT_FAILURE); }
    char* endptr;
    pid_t pid_val = (pid_t)strtol(argv[1], &endptr, 10);
    if (*endptr != '\0') { fprintf(stderr, "ping: Invalid PID\n"); exit(EXIT_FAILURE); }
    int sig_val = strtol(argv[2], &endptr, 10);
    if (*endptr != '\0') { fprintf(stderr, "ping: Invalid signal number\n"); exit(EXIT_FAILURE); }

    int signal_to_send = sig_val % 32;
    if (kill(pid_val, 0) == -1 && errno == ESRCH) {
        fprintf(stderr, "No such process found\n");
    } else if (kill(pid_val, signal_to_send) == 0) {
        printf("Sent signal %d to process with pid %d\n", signal_to_send, pid_val);
    } else {
        perror("ping: kill");
    }
}

/**
 * @brief Built-in 'fg' command to bring a job to the foreground.
 */
void execute_fg(char** argv, int argc) {
    BackgroundJob* job = NULL;
    if (argc == 0) { job = get_most_recent_job(); }
    else if (argc == 1) {
        char* endptr; long job_id_val = strtol(argv[0], &endptr, 10);
        if (*endptr != '\0') { fprintf(stderr, "fg: invalid job id\n"); return; }
        job = find_job_by_id((int)job_id_val);
    } else { fprintf(stderr, "fg: Too many arguments\n"); return; }

    if (job == NULL) { fprintf(stderr, "fg: No such job\n"); return; }

    printf("%s\n", job->command_name);

    // If the job was stopped, send SIGCONT to its process group to resume it.
    if (job->state == STOPPED) {
        if (kill(-job->pid, SIGCONT) < 0) { perror("fg: kill (SIGCONT)"); return; }
    }

    g_foreground_pid = job->pid;
    pid_t pid = job->pid;
    char command_name_copy[MAX_INPUT_SIZE];
    strcpy(command_name_copy, job->command_name);
    remove_job_by_pid(pid); // It's no longer a background job.

    signal(SIGINT, handle_sigint);
    signal(SIGTSTP, handle_sigtstp);
    int status;
    waitpid(pid, &status, WUNTRACED); // Wait for it to finish or stop again.
    signal(SIGINT, SIG_IGN);
    signal(SIGTSTP, SIG_IGN);

    if (WIFSTOPPED(status)) {
        add_job(pid, command_name_copy, STOPPED);
        BackgroundJob* new_job_entry = get_most_recent_job();
        if (new_job_entry) printf("[%d] Stopped %s\n", new_job_entry->job_id, new_job_entry->command_name);
        fflush(stdout);
    }
    g_foreground_pid = 0;
}

/**
 * @brief Built-in 'bg' command to resume a stopped job in the background.
 */
void execute_bg(char** argv, int argc) {
    if (argc != 1) { fprintf(stderr, "bg: job ID required\n"); return; }
    char* endptr; long job_id_val = strtol(argv[0], &endptr, 10);
    if (*endptr != '\0') { fprintf(stderr, "bg: invalid job id\n"); return; }

    BackgroundJob* job = find_job_by_id((int)job_id_val);
    if (job == NULL) { fprintf(stderr, "bg: No such job\n"); return; }
    if (job->state == RUNNING) { fprintf(stderr, "bg: Job already running\n"); return; }

    if (kill(-job->pid, SIGCONT) < 0) { perror("bg: kill (SIGCONT)"); return; }
    job->state = RUNNING;
    printf("[%d] %s &\n", job->job_id, job->command_name);
}