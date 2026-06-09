#ifndef SHAM_H
#define SHAM_H

#include <stdint.h> // For uint32_t, etc.

#define PAYLOAD_SIZE 1024
#define TIMEOUT_SEC 1 // Timeout for waiting for an ACK

// Control flags for our packet header
#define FLAG_SYN 0x1 // Start connection
#define FLAG_ACK 0x2 // Acknowledgment
#define FLAG_FIN 0x4 // End connection

// Make sure the compiler doesn't add padding to our struct
#pragma pack(push, 1)
struct sham_header {
    uint32_t seq_num;
    uint32_t ack_num;
    uint16_t flags;
    uint16_t window_size; // For flow control
};

struct sham_packet {
    struct sham_header header;
    char data[PAYLOAD_SIZE];
};
#pragma pack(pop)

#endif // SHAM_H