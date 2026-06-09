#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <time.h>
#include <openssl/evp.h>
#include <sys/select.h>
#include <stdbool.h>

#include "sham.h"
#include "logger.h"

#define RECV_WINDOW_SIZE 20 // Buffer for out-of-order packets

// Struct to hold a packet in our receiver buffer
typedef struct {
    struct sham_packet packet;
    size_t len;
    bool received;
} buffered_packet_t;

void die(const char *s) { perror(s); exit(1); }

// Calculates and prints the MD5 hash of the received file
void print_md5_sum(const char* filepath) {
    unsigned char c[EVP_MAX_MD_SIZE];
    unsigned int md_len;
    FILE *inFile = fopen(filepath, "rb");
    if (!inFile) { printf("%s can't be opened.\n", filepath); return; }

    EVP_MD_CTX *mdctx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(mdctx, EVP_md5(), NULL);
    
    int bytes;
    unsigned char data[1024];
    while ((bytes = fread(data, 1, 1024, inFile)) != 0) {
        EVP_DigestUpdate(mdctx, data, bytes);
    }
    
    EVP_DigestFinal_ex(mdctx, c, &md_len);
    EVP_MD_CTX_free(mdctx);
    
    printf("MD5: ");
    for(unsigned int i = 0; i < md_len; i++) printf("%02x", c[i]);
    printf("\n");
    fclose(inFile);
}

void handle_file_transfer(int sockfd, struct sockaddr_in* client_addr, socklen_t client_len, double loss_rate);
void handle_chat_mode(int sockfd, struct sockaddr_in* client_addr, socklen_t client_len, double loss_rate);

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <port> [--chat] [loss_rate]\n", argv[0]);
        exit(1);
    }
    init_logger("server");

    int port = atoi(argv[1]);
    bool chat_mode = false;
    double loss_rate = 0.0;

    // Simple argument parsing
    for (int i = 2; i < argc; ++i) {
        if (strcmp(argv[i], "--chat") == 0) chat_mode = true;
        else loss_rate = atof(argv[i]);
    }
    
    int sockfd;
    struct sockaddr_in server_addr;
    if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0) die("socket");

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);

    if (bind(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) die("bind");
    printf("Server listening on port %d...\n", port);

    // --- 3-Way Handshake ---
    struct sham_packet packet;
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);
    printf("Waiting for connection...\n");
    recvfrom(sockfd, &packet.header, sizeof(packet.header), 0, (struct sockaddr *)&client_addr, &client_len);
    
    if (packet.header.flags == FLAG_SYN) {
        log_event("RCV SYN SEQ=%u", packet.header.seq_num);
        struct sham_packet syn_ack_packet;
        syn_ack_packet.header.seq_num = rand();
        syn_ack_packet.header.ack_num = packet.header.seq_num + 1;
        syn_ack_packet.header.flags = FLAG_SYN | FLAG_ACK;
        log_event("SND SYN-ACK SEQ=%u ACK=%u", syn_ack_packet.header.seq_num, syn_ack_packet.header.ack_num);
        sendto(sockfd, &syn_ack_packet.header, sizeof(syn_ack_packet.header), 0, (struct sockaddr *)&client_addr, client_len);
        
        recvfrom(sockfd, &packet.header, sizeof(packet.header), 0, (struct sockaddr *)&client_addr, &client_len);
        if (packet.header.flags == FLAG_ACK) {
            log_event("RCV ACK FOR SYN");
            printf("Connection established.\n");

            if (chat_mode) {
                handle_chat_mode(sockfd, &client_addr, client_len, loss_rate);
            } else {
                handle_file_transfer(sockfd, &client_addr, client_len, loss_rate);
            }
        }
    }
    
    close(sockfd);
    close_logger();
    return 0;
}

void handle_file_transfer(int sockfd, struct sockaddr_in* client_addr, socklen_t client_len, double loss_rate) {
    struct sham_packet packet;
    uint32_t expected_seq_num = 0;
    
    // Buffer for out-of-order packets
    buffered_packet_t recv_window[RECV_WINDOW_SIZE];
    memset(recv_window, 0, sizeof(recv_window));
    uint32_t buffer_capacity = RECV_WINDOW_SIZE * PAYLOAD_SIZE;
    uint32_t buffered_bytes = 0;
    
    // First packet after handshake is the filename
    ssize_t received_bytes = recvfrom(sockfd, &packet, sizeof(packet), 0, (struct sockaddr *)client_addr, &client_len);
    if (received_bytes < 0) die("recvfrom filename");
    log_event("RCV DATA SEQ=%u LEN=%zu", packet.header.seq_num, received_bytes - sizeof(packet.header));
    
    char output_filename[PAYLOAD_SIZE];
    strncpy(output_filename, packet.data, PAYLOAD_SIZE);
    FILE* outFile = fopen(output_filename, "wb");
    if (!outFile) die("fopen output file");
    printf("Receiving data for file: %s\n", output_filename);
    
    // Send ACK for the filename packet
    struct sham_packet ack_packet;
    expected_seq_num = packet.header.seq_num + (received_bytes - sizeof(packet.header));
    ack_packet.header.ack_num = expected_seq_num;
    ack_packet.header.flags = FLAG_ACK;
    ack_packet.header.window_size = buffer_capacity;
    log_event("SND ACK=%u WIN=%u", ack_packet.header.ack_num, ack_packet.header.window_size);
    sendto(sockfd, &ack_packet.header, sizeof(ack_packet.header), 0, (struct sockaddr *)client_addr, client_len);

    // Main loop to get file data
    while ((received_bytes = recvfrom(sockfd, &packet, sizeof(packet), 0, (struct sockaddr *)client_addr, &client_len)) > 0) {
        // Simulate packet loss
        if ((double)rand() / RAND_MAX < loss_rate) {
            log_event("DROP DATA SEQ=%u", packet.header.seq_num);
            continue;
        }

        if (packet.header.flags & FLAG_FIN) {
            log_event("RCV FIN SEQ=%u", packet.header.seq_num);
            // 4-way handshake part 2: respond to FIN with an ACK
            ack_packet.header.ack_num = packet.header.seq_num + 1;
            log_event("SND ACK FOR FIN");
            sendto(sockfd, &ack_packet.header, sizeof(ack_packet.header), 0, (struct sockaddr*)client_addr, client_len);
            break; 
        }
        log_event("RCV DATA SEQ=%u LEN=%zu", packet.header.seq_num, received_bytes - sizeof(packet.header));

        // If it's the packet we were waiting for
        if (packet.header.seq_num == expected_seq_num) {
            size_t data_len = received_bytes - sizeof(packet.header);
            fwrite(packet.data, 1, data_len, outFile);
            expected_seq_num += data_len;
            
            // Check buffer for any packets that can now be written
            while (1) {
                int buffer_index = (expected_seq_num / PAYLOAD_SIZE) % RECV_WINDOW_SIZE;
                if (recv_window[buffer_index].received) {
                    size_t buffered_len = recv_window[buffer_index].len - sizeof(struct sham_header);
                    fwrite(recv_window[buffer_index].packet.data, 1, buffered_len, outFile);
                    expected_seq_num += buffered_len;
                    buffered_bytes -= buffered_len;
                    recv_window[buffer_index].received = false; // Mark buffer slot as free
                } else {
                    break; // No more in-order packets in buffer
                }
            }
        } else if (packet.header.seq_num > expected_seq_num) { // Out-of-order packet, buffer it
            int buffer_index = (packet.header.seq_num / PAYLOAD_SIZE) % RECV_WINDOW_SIZE;
            if (!recv_window[buffer_index].received) {
                memcpy(&recv_window[buffer_index].packet, &packet, received_bytes);
                recv_window[buffer_index].len = received_bytes;
                recv_window[buffer_index].received = true;
                buffered_bytes += received_bytes - sizeof(struct sham_header);
            }
        }
        // If seq < expected_seq_num, it's a duplicate of an old packet, just re-ACK

        // Send cumulative ACK for the highest in-order byte received
        ack_packet.header.ack_num = expected_seq_num;
        ack_packet.header.window_size = (buffer_capacity > buffered_bytes) ? (buffer_capacity - buffered_bytes) : 0;
        log_event("SND ACK=%u WIN=%u", ack_packet.header.ack_num, ack_packet.header.window_size);
        sendto(sockfd, &ack_packet.header, sizeof(ack_packet.header), 0, (struct sockaddr *)client_addr, client_len);
    }
    
    fclose(outFile);
    print_md5_sum(output_filename);
    printf("File transfer complete for %s.\n", output_filename);
}

void handle_chat_mode(int sockfd, struct sockaddr_in* client_addr, socklen_t client_len, double loss_rate) {
    (void)loss_rate;
    
    fd_set read_fds;
    char buffer[PAYLOAD_SIZE];
    printf("Chat mode activated. Type '/quit' to exit.\n");

    while (1) {
        FD_ZERO(&read_fds);
        FD_SET(sockfd, &read_fds);
        FD_SET(STDIN_FILENO, &read_fds); // Watch keyboard input

        if (select(sockfd + 1, &read_fds, NULL, NULL, NULL) < 0) die("select");

        // Check for keyboard input (from server admin)
        if (FD_ISSET(STDIN_FILENO, &read_fds)) {
            if (fgets(buffer, PAYLOAD_SIZE, stdin)) {
                struct sham_packet data_packet;
                if (strncmp(buffer, "/quit\n", 6) == 0) {
                    // When server quits, just send FIN and break.
                    // The other side will detect the FIN and respond.
                    data_packet.header.flags = FLAG_FIN;
                    log_event("SND FIN");
                    sendto(sockfd, &data_packet.header, sizeof(data_packet.header), 0, (struct sockaddr*)client_addr, client_len);
                    break;
                }
                // Send a regular chat message
                data_packet.header.flags = 0;
                strncpy(data_packet.data, buffer, PAYLOAD_SIZE);
                sendto(sockfd, &data_packet, sizeof(data_packet.header) + strlen(buffer) + 1, 0, (struct sockaddr*)client_addr, client_len);
            }
        }

        // Check for network input (from client)
        if (FD_ISSET(sockfd, &read_fds)) {
            struct sham_packet packet;
            ssize_t len = recvfrom(sockfd, &packet, sizeof(packet), 0, NULL, NULL);
            if (len <= 0) break; // Client disconnected unexpectedly

            if (packet.header.flags & FLAG_FIN) {
                printf("Client initiated termination.\n");
                log_event("RCV FIN");

                // --- HANDSHAKE FIX ---
                // The client sent a FIN, so we must complete the handshake.
                struct sham_packet response_packet;

                // 1. Acknowledge the client's FIN
                response_packet.header.flags = FLAG_ACK;
                log_event("SND ACK FOR FIN");
                sendto(sockfd, &response_packet.header, sizeof(response_packet.header), 0, (struct sockaddr*)client_addr, client_len);

                // 2. Send our own FIN
                response_packet.header.flags = FLAG_FIN;
                log_event("SND FIN");
                sendto(sockfd, &response_packet.header, sizeof(response_packet.header), 0, (struct sockaddr*)client_addr, client_len);
                
                // Connection is now closing, so we break the loop.
                break;
            }
            
            // Print a regular chat message from the client
            printf("Client: %s", packet.data);
        }
    }
    printf("Chat session terminated.\n");
}