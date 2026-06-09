#include "shell.h"

// Global array to store tokens and a counter.
static Token tokens[MAX_TOKENS];
static int token_count;
static int current_token_pos; // For the recursive descent parser

/**
 * @brief Frees the memory allocated for each token's value.
 */
void free_tokens() {
    for (int i = 0; i < token_count; i++) {
        free(tokens[i].value);
        tokens[i].value = NULL;
    }
    token_count = 0;
}

/**
 * @brief Converts an input string into a sequence of tokens.
 * @param input The command string to tokenize.
 * @return true on success.
 */
bool tokenize(char* input) {
    free_tokens();
    int i = 0;
    while (input[i] != '\0' && token_count < MAX_TOKENS) {
        if (isspace(input[i])) { i++; continue; }

        // Handle two-character tokens first (e.g., >>)
        if (strncmp(&input[i], ">>", 2) == 0) {
            tokens[token_count++] = (Token){strndup(">>", 2), TOKEN_REDIRECT_APPEND};
            i += 2;
            continue;
        }

        // Handle one-character special tokens
        char* special_chars = "><|;&";
        char* found = strchr(special_chars, input[i]);
        if (found) {
            TokenType type;
            switch(input[i]) {
                case '>': type = TOKEN_REDIRECT_OUT; break;
                case '<': type = TOKEN_REDIRECT_IN;  break;
                case '|': type = TOKEN_PIPE;         break;
                case ';': type = TOKEN_SEMICOLON;    break;
                case '&': type = TOKEN_AMPERSAND;    break;
                default:  type = TOKEN_NAME; // Should not happen
            }
            tokens[token_count++] = (Token){strndup(&input[i], 1), type};
            i++;
            continue;
        }

        // Handle names (commands, arguments, filenames)
        int start = i;
        while (input[i] != '\0' && !isspace(input[i]) && !strchr(special_chars, input[i])) {
            i++;
        }
        tokens[token_count++] = (Token){strndup(&input[start], i - start), TOKEN_NAME};
    }
    tokens[token_count].type = TOKEN_EOF; // Mark the end of tokens
    return true;
}

// --- Recursive Descent Parser Functions ---
// These functions validate the token sequence against the specified grammar.

static TokenType peek() { return tokens[current_token_pos].type; }
static void consume() { if (peek() != TOKEN_EOF) current_token_pos++; }
static bool expect(TokenType type) { if (peek() == type) { consume(); return true; } return false; }
static bool parse_redirect() { if (peek() == TOKEN_REDIRECT_IN || peek() == TOKEN_REDIRECT_OUT || peek() == TOKEN_REDIRECT_APPEND) { consume(); return expect(TOKEN_NAME); } return false; }
static bool parse_atomic() { if (!expect(TOKEN_NAME)) return false; while (peek() != TOKEN_EOF) { if (peek() == TOKEN_NAME) consume(); else if (parse_redirect()) {} else break; } return true; }
static bool parse_cmd_group() { if (!parse_atomic()) return false; while (expect(TOKEN_PIPE)) { if (!parse_atomic()) return false; } return true; }

static bool parse_shell_cmd() {
    if (peek() == TOKEN_EOF) return true; // Empty command is valid
    if (!parse_cmd_group()) return false;

    while (peek() == TOKEN_SEMICOLON || peek() == TOKEN_AMPERSAND) {
        TokenType separator = peek();
        consume();
        
        // A trailing '&' is allowed, but a trailing ';' is not.
        if (peek() == TOKEN_EOF) {
            return (separator == TOKEN_AMPERSAND);
        }
        
        // Two separators in a row (e.g., cmd ;; cmd) is invalid.
        if (peek() == TOKEN_SEMICOLON || peek() == TOKEN_AMPERSAND) return false;

        if (!parse_cmd_group()) return false;
    }

    return (peek() == TOKEN_EOF);
}

// --- Public Interface ---

/**
 * @brief Main parsing function that tokenizes and validates the command.
 * @param input The raw command string.
 * @return true if the command syntax is valid, false otherwise.
 */
bool parse_command(char* input) {
    if (!tokenize(input)) return false;
    current_token_pos = 0;
    bool is_valid = parse_shell_cmd();
    if (peek() != TOKEN_EOF) is_valid = false; // Ensure all tokens were consumed
    if (!is_valid) free_tokens();
    return is_valid;
}
Token* get_tokens() { return tokens; }
int get_token_count() { return token_count; }