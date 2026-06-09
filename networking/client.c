#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <time.h>
#include <sys/select.h>
#include <sys/time.h>

#include "sham.h"
#include "logger.h"

#define WINDOW_SIZE 10 // Sender's window size in packets

// Tracks a packet that's been sent but not ACKed yet
typedef struct {
    struct sham_packet packet;
    size_t packet_len;
    struct timeval time_sent;
    bool acked;
} inflight_packet_t;

void die(const char *s) { perror(s); exit(1); }

void handle_file_transfer_client(int sockfd, struct sockaddr_in* server_addr, socklen_t server_len, const char* input_filename, const char* output_filename);
void handle_chat_client(int sockfd, struct sockaddr_in* server_addr, socklen_t server_len);

int main(int argc, char *argv[]) {
    if (argc < 4) {
        fprintf(stderr, "Usage: %s <server_ip> <server_port> [--chat | <input_file> <output_file>]\n", argv[0]);
        exit(1);
    }
    init_logger("client");

    const char *server_ip = argv[1];
    int port = atoi(argv[2]);
    bool chat_mode = false;
    const char* input_filename = NULL;
    const char* output_filename = NULL;
    
    // Check for chat mode or file transfer mode
    if (strcmp(argv[3], "--chat") == 0) {
        chat_mode = true;
    } else if (argc >= 5) {
        input_filename = argv[3];
        output_filename = argv[4];
    } else {
        fprintf(stderr, "Invalid arguments for file transfer mode.\n"); exit(1);
    }
    
    int sockfd;
    struct sockaddr_in server_addr;
    if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0) die("socket");

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    inet_pton(AF_INET, server_ip, &server_addr.sin_addr);
    
    // --- 3-Way Handshake ---
    srand(time(NULL));
    uint32_t seq_num = rand();
    struct sham_packet packet, syn_packet, ack_packet;
    
    syn_packet.header.seq_num = seq_num;
    syn_packet.header.flags = FLAG_SYN;
    log_event("SND SYN SEQ=%u", seq_num);
    sendto(sockfd, &syn_packet.header, sizeof(syn_packet.header), 0, (struct sockaddr *)&server_addr, sizeof(server_addr));
    
    recvfrom(sockfd, &packet.header, sizeof(packet.header), 0, NULL, NULL);
    if ((packet.header.flags == (FLAG_SYN | FLAG_ACK)) && (packet.header.ack_num == seq_num + 1)) {
        log_event("RCV SYN-ACK SEQ=%u ACK=%u", packet.header.seq_num, packet.header.ack_num);
        ack_packet.header.ack_num = packet.header.seq_num + 1;
        ack_packet.header.flags = FLAG_ACK;
        log_event("SND ACK FOR SYN");
        sendto(sockfd, &ack_packet.header, sizeof(ack_packet.header), 0, (struct sockaddr *)&server_addr, sizeof(server_addr));
        printf("Connection established.\n");
    } else { 
        fprintf(stderr, "Handshake failed.\n"); exit(1); 
    }

    if (chat_mode) {
        handle_chat_client(sockfd, &server_addr, sizeof(server_addr));
    } else {
        handle_file_transfer_client(sockfd, &server_addr, sizeof(server_addr), input_filename, output_filename);
    }
    
    close(sockfd);
    close_logger();
    return 0;
}

void handle_file_transfer_client(int sockfd, struct sockaddr_in* server_addr, socklen_t server_len, const char* input_filename, const char* output_filename) {
    uint32_t seq_num = 1; // Start with a clean sequence number for data
    FILE* inFile = fopen(input_filename, "rb");
    if (!inFile) die("fopen input file");

    // Send the output filename first
    struct sham_packet packet;
    packet.header.seq_num = seq_num;
    packet.header.flags = 0;
    strncpy(packet.data, output_filename, PAYLOAD_SIZE);
    size_t filename_len = strlen(output_filename) + 1;
    log_event("SND DATA SEQ=%u LEN=%zu", seq_num, filename_len);
    sendto(sockfd, &packet, sizeof(packet.header) + filename_len, 0, (struct sockaddr *)server_addr, server_len);
    
    recvfrom(sockfd, &packet.header, sizeof(packet.header), 0, NULL, NULL); // Wait for ACK
    log_event("RCV ACK=%u", packet.header.ack_num);
    
    // --- Sliding Window Setup ---
    inflight_packet_t window[WINDOW_SIZE];
    memset(window, 0, sizeof(window));
    uint32_t send_base = packet.header.ack_num;
    uint32_t next_seq_num = packet.header.ack_num;
    uint32_t receiver_window_size = packet.header.window_size;
    bool file_read_complete = false;

    // Main event loop: keep going until the file is read and all packets are ACKed
    while (!file_read_complete || send_base < next_seq_num) {
        // Send new packets if there's room in our window and the receiver's window
        while ((next_seq_num - send_base < WINDOW_SIZE * PAYLOAD_SIZE) && (next_seq_num - send_base < receiver_window_size) && !file_read_complete) {
            int window_index = (next_seq_num / PAYLOAD_SIZE) % WINDOW_SIZE;
            
            size_t bytes_read = fread(window[window_index].packet.data, 1, PAYLOAD_SIZE, inFile);
            if (bytes_read > 0) {
                window[window_index].packet.header.seq_num = next_seq_num;
                window[window_index].packet.header.flags = 0;
                window[window_index].packet_len = sizeof(struct sham_header) + bytes_read;
                window[window_index].acked = false;
                gettimeofday(&window[window_index].time_sent, NULL);
                
                log_event("SND DATA SEQ=%u LEN=%zu", next_seq_num, bytes_read);
                sendto(sockfd, &window[window_index].packet, window[window_index].packet_len, 0, (struct sockaddr *)server_addr, server_len);
                next_seq_num += bytes_read;
            } else {
                file_read_complete = true; // Reached end of file
                break;
            }
        }
        
        // Wait for incoming ACKs, but with a short timeout
        fd_set read_fds; FD_ZERO(&read_fds); FD_SET(sockfd, &read_fds);
        struct timeval timeout = {0, 100000}; // 100ms
        if (select(sockfd + 1, &read_fds, NULL, NULL, &timeout) > 0) {
            recvfrom(sockfd, &packet.header, sizeof(packet.header), 0, NULL, NULL);
            log_event("RCV ACK=%u WIN=%u", packet.header.ack_num, packet.header.window_size);
            receiver_window_size = packet.header.window_size; // Update flow control window
            
            // This is a cumulative ACK, so update our send_base
            if (packet.header.ack_num > send_base) {
                send_base = packet.header.ack_num;
            }
        }

        // Check for timeouts on any packets still in flight
        struct timeval current_time, diff;
        gettimeofday(&current_time, NULL);
        for (int i = 0; i < WINDOW_SIZE; i++) {
            // Check if packet exists and if its sequence number is still un-acked
            if (window[i].packet_len > 0 && window[i].packet.header.seq_num < send_base) {
                window[i].acked = true; // Mark as acked by cumulative ack
                window[i].packet_len = 0;
            } else if (!window[i].acked && window[i].packet_len > 0) {
                // Check if TIMEOUT_SEC has passed since it was sent
                timersub(&current_time, &window[i].time_sent, &diff);
                if (diff.tv_sec >= TIMEOUT_SEC) {
                    log_event("TIMEOUT SEQ=%u", window[i].packet.header.seq_num);
                    log_event("RETX DATA SEQ=%u LEN=%zu", window[i].packet.header.seq_num, window[i].packet_len - sizeof(struct sham_header));
                    sendto(sockfd, &window[i].packet, window[i].packet_len, 0, (struct sockaddr *)server_addr, server_len);
                    gettimeofday(&window[i].time_sent, NULL); // Reset timer
                }
            }
        }
    }
    
    fclose(inFile);
    
    // --- 4-Way Handshake ---
    struct sham_packet fin_packet;
    fin_packet.header.flags = FLAG_FIN;
    fin_packet.header.seq_num = next_seq_num;
    log_event("SND FIN SEQ=%u", fin_packet.header.seq_num);
    sendto(sockfd, &fin_packet.header, sizeof(fin_packet.header), 0, (struct sockaddr *)server_addr, server_len);
    
    // Wait for the ACK of our FIN
    recvfrom(sockfd, &packet.header, sizeof(packet.header), 0, NULL, NULL);
    if(packet.header.flags == FLAG_ACK) log_event("RCV ACK FOR FIN");

    printf("File transfer complete.\n");
}

void handle_chat_client(int sockfd, struct sockaddr_in* server_addr, socklen_t server_len) {
    fd_set read_fds;
    char buffer[PAYLOAD_SIZE];
    printf("Chat mode activated. Type '/quit' to exit.\n");

    while (1) {
        FD_ZERO(&read_fds);
        FD_SET(sockfd, &read_fds);
        FD_SET(STDIN_FILENO, &read_fds);

        if (select(sockfd + 1, &read_fds, NULL, NULL, NULL) < 0) die("select");

        if (FD_ISSET(STDIN_FILENO, &read_fds)) {
            if (fgets(buffer, PAYLOAD_SIZE, stdin)) {
                struct sham_packet data_packet;
                if (strncmp(buffer, "/quit\n", 6) == 0) {
                    // Start 4-way handshake
                    data_packet.header.flags = FLAG_FIN;
                    log_event("SND FIN");
                    sendto(sockfd, &data_packet, sizeof(data_packet.header), 0, (struct sockaddr*)server_addr, server_len);
                    
                    // Wait for server's ACK, then server's FIN, then send final ACK
                    recvfrom(sockfd, &data_packet.header, sizeof(data_packet.header), 0, NULL, NULL);
                    recvfrom(sockfd, &data_packet.header, sizeof(data_packet.header), 0, NULL, NULL);
                    data_packet.header.flags = FLAG_ACK;
                    sendto(sockfd, &data_packet, sizeof(data_packet.header), 0, (struct sockaddr*)server_addr, server_len);
                    break;
                }
                data_packet.header.flags = 0;
                strncpy(data_packet.data, buffer, PAYLOAD_SIZE);
                sendto(sockfd, &data_packet, sizeof(data_packet.header) + strlen(buffer) + 1, 0, (struct sockaddr*)server_addr, server_len);
            }
        }

        if (FD_ISSET(sockfd, &read_fds)) {
            struct sham_packet packet;
            recvfrom(sockfd, &packet, sizeof(packet), 0, NULL, NULL);

            if (packet.header.flags & FLAG_FIN) {
                printf("Server closed the connection.\n");
                break;
            }
            printf("Server: %s", packet.data);
        }
    }
    printf("Chat session terminated.\n");
}