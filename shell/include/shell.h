#ifndef SHELL_H
#define SHELL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <pwd.h>
#include <stdbool.h>
#include <dirent.h>
#include <ctype.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>

#define MAX_INPUT_SIZE 4096
#define MAX_TOKENS 512
#define HISTORY_SIZE 15
#define MAX_BG_JOBS 64

// Different types of tokens for the parser
typedef enum {
    TOKEN_NAME, TOKEN_PIPE, TOKEN_REDIRECT_IN, TOKEN_REDIRECT_OUT,
    TOKEN_REDIRECT_APPEND, TOKEN_SEMICOLON, TOKEN_AMPERSAND, TOKEN_EOF,
} TokenType;

// A token has a string value and a type
typedef struct {
    char* value;
    TokenType type;
} Token;

// State of a background job
typedef enum { RUNNING, STOPPED } JobState;

// Struct to hold info about a background job
typedef struct {
    pid_t pid;
    char command_name[MAX_INPUT_SIZE];
    int job_id;
    JobState state;
} BackgroundJob;

// --- Global Variables ---
extern char shell_home_dir[PATH_MAX];
extern char previous_dir[PATH_MAX];
extern volatile pid_t g_foreground_pid;


// --- Function Prototypes ---
void init_shell();
void cleanup_shell();
void dispatch_command_groups(Token* tokens, int token_count, const char* original_input);
void display_prompt();
char* read_input();
bool parse_command(char* input);
Token* get_tokens();
int get_token_count();

void execute_pipeline(Token* tokens, int token_count);
void reap_background_jobs();
void execute_command_group(Token* tokens, int token_count, bool is_background, const char* full_command_str);

void handle_sigint(int sig);
void handle_sigtstp(int sig);

void add_job(pid_t pid, const char* command_name, JobState state);
void remove_job_by_pid(pid_t pid);
BackgroundJob* find_job_by_id(int job_id);
BackgroundJob* get_most_recent_job();
const BackgroundJob* get_bg_jobs();
int get_bg_job_count();

void add_to_log(const char* command);
void load_history();
void save_history();

void execute_hop(const Token* tokens, int token_count);
void execute_reveal(char** argv, int argc);
void execute_log(char** argv, int argc, const char* original_input);
void execute_activities(char** argv, int argc);
void execute_ping(char** argv, int argc);
void execute_fg(char** argv, int argc);
void execute_bg(char** argv, int argc);

#endif // SHELL_H