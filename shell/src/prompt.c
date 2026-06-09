#include "shell.h"

/**
 * @brief Displays the shell prompt in the format <Username@SystemName:current_path>.
 * Replaces the shell's home directory path with '~' for brevity.
 */
void display_prompt() {
    char username[LOGIN_NAME_MAX];
    char hostname[HOST_NAME_MAX];
    char current_dir_full[PATH_MAX];
    char current_dir_display[PATH_MAX];

    // Get username from user ID.
    struct passwd *pw = getpwuid(geteuid());
    if (pw != NULL) {
        strncpy(username, pw->pw_name, LOGIN_NAME_MAX - 1);
        username[LOGIN_NAME_MAX - 1] = '\0';
    } else {
        strcpy(username, "user");
    }

    // Get system hostname.
    if (gethostname(hostname, HOST_NAME_MAX) != 0) {
        strcpy(hostname, "system");
    }

    // Get current working directory and format it for display.
    if (getcwd(current_dir_full, sizeof(current_dir_full)) != NULL) {
        // Check if the current directory is an ancestor of the shell's home directory.
        if (strncmp(current_dir_full, shell_home_dir, strlen(shell_home_dir)) == 0) {
            // If it is, replace the home path with '~'.
            snprintf(current_dir_display, PATH_MAX, "~%s", current_dir_full + strlen(shell_home_dir));
        } else {
            // Otherwise, show the full absolute path.
            strncpy(current_dir_display, current_dir_full, PATH_MAX - 1);
            current_dir_display[PATH_MAX - 1] = '\0';
        }
    } else {
        // If getcwd fails, display a question mark.
        strcpy(current_dir_display, "?");
    }

    printf("<%s@%s:%s> ", username, hostname, current_dir_display);
    fflush(stdout); // Ensure the prompt is displayed immediately.
}