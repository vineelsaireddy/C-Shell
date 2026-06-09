#include "shell.h"

static BackgroundJob bg_jobs[MAX_BG_JOBS];
static int bg_job_count = 0;
static int next_job_id = 1;

// Add a new background job to our list
void add_job(pid_t pid, const char* command_name, JobState state) {
    if (bg_job_count < MAX_BG_JOBS) {
        bg_jobs[bg_job_count].pid = pid;
        bg_jobs[bg_job_count].job_id = next_job_id++;
        bg_jobs[bg_job_count].state = state;
        strncpy(bg_jobs[bg_job_count].command_name, command_name, MAX_INPUT_SIZE - 1);
        bg_jobs[bg_job_count].command_name[MAX_INPUT_SIZE - 1] = '\0';
        bg_job_count++;
    }
}

// Remove a job from the list by its PID
void remove_job_by_pid(pid_t pid) {
    int found_index = -1;
    for (int i = 0; i < bg_job_count; i++) {
        if (bg_jobs[i].pid == pid) { found_index = i; break; }
    }
    if (found_index != -1) {
        for (int i = found_index; i < bg_job_count - 1; i++) {
            bg_jobs[i] = bg_jobs[i + 1];
        }
        bg_job_count--;
    }
}

// Check for any background jobs that have finished or stopped
void reap_background_jobs() {
    int status;
    pid_t pid;
    // WNOHANG: don't block. WUNTRACED: report stopped children too.
    while ((pid = waitpid(-1, &status, WNOHANG | WUNTRACED)) > 0) {
        int job_idx = -1;
        for(int i = 0; i < bg_job_count; i++) {
            if (bg_jobs[i].pid == pid) { job_idx = i; break; }
        }
        if (job_idx == -1) continue;

        if (WIFSTOPPED(status)) {
            bg_jobs[job_idx].state = STOPPED;
        } else {
            // Process terminated, so print message and remove it
            if (WIFEXITED(status)) {
                printf("%s with pid %d exited normally\n", bg_jobs[job_idx].command_name, pid);
            } else {
                printf("%s with pid %d exited abnormally\n", bg_jobs[job_idx].command_name, pid);
            }
            fflush(stdout);
            remove_job_by_pid(pid);
        }
    }
}

// Fork and execute a command group (which could be a pipeline)
void execute_command_group(Token* tokens, int token_count, bool is_background, const char* full_command_str) {
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); return; }

    if (pid == 0) { // Child process
        setpgid(0, 0); // Put child in its own process group for job control
        signal(SIGINT, SIG_DFL); signal(SIGTSTP, SIG_DFL);
        if (is_background) {
            int fd = open("/dev/null", O_RDONLY);
            if(fd != -1) { dup2(fd, STDIN_FILENO); close(fd); }
        }
        execute_pipeline(tokens, token_count);
        exit(EXIT_SUCCESS);
    } 
    else { // Parent process
        setpgid(pid, pid);
        if (is_background) {
            add_job(pid, full_command_str, RUNNING);
            fprintf(stderr, "[%d] %d\n", next_job_id - 1, pid);
        } else {
            g_foreground_pid = pid; // Mark this as the foreground process.
            
            // Parent should handle signals while waiting for foreground child.
            signal(SIGINT, handle_sigint);
            signal(SIGTSTP, handle_sigtstp);

            int status;
            // Wait for child to terminate or stop.
            waitpid(pid, &status, WUNTRACED);
            
            // After child finishes, parent should ignore signals again.
            signal(SIGINT, SIG_IGN);
            signal(SIGTSTP, SIG_IGN);

            // If the process was stopped (by Ctrl+Z), add it to background jobs.
            if (WIFSTOPPED(status)) {
                add_job(pid, full_command_str, STOPPED);
                // Find the job ID we just assigned to print the message.
                BackgroundJob* new_job_entry = get_most_recent_job();
                if (new_job_entry) {
                    printf("[%d] Stopped %s\n", new_job_entry->job_id, full_command_str);
                    fflush(stdout);
                }
            }
            g_foreground_pid = 0; // No more foreground process.
        }
    }
}

BackgroundJob* find_job_by_id(int job_id) {
    for (int i = 0; i < bg_job_count; i++) {
        if (bg_jobs[i].job_id == job_id) return &bg_jobs[i];
    }
    return NULL;
}

BackgroundJob* get_most_recent_job() {
    if (bg_job_count == 0) return NULL;
    return &bg_jobs[bg_job_count - 1];
}

const BackgroundJob* get_bg_jobs() { return bg_jobs; }
int get_bg_job_count() { return bg_job_count; }