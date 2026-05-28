#ifndef _WIZCHIP_UDP_LATENCY_COMMON_H_
#define _WIZCHIP_UDP_LATENCY_COMMON_H_

#include <stdbool.h>
#include <stdint.h>

/* Config */

#define UDP_LATENCY_SERVER_MAC_LAST 0x01
#define UDP_LATENCY_CLIENT_MAC_LAST 0x02
#define UDP_LATENCY_SERVER_IP_LAST 2
#define UDP_LATENCY_CLIENT_IP_LAST 3

#define PORT_UDP_LATENCY_SERVER 5000
#define PORT_UDP_LATENCY_CLIENT 5001

#define UDP_LATENCY_PAYLOAD_SIZE 1024

#define UDP_LATENCY_CLIENT_INTERVAL_MS 10
#define UDP_LATENCY_CLIENT_TIMEOUT_MS 1000
#define UDP_LATENCY_LINK_TIMEOUT_MS 10000
#define UDP_LATENCY_LINK_RETRY_INTERVAL_MS 500
#define UDP_LATENCY_TEST_COUNT 1010 /* 0: run forever */
#define UDP_LATENCY_SERVER_PRINT_EVERY 100

/* Constants */

#define ETHERNET_BUF_MAX_SIZE (1024 * 2)

#define SOCKET_UDP_LATENCY 0

#define UDP_LATENCY_MAGIC 0x1337  /* TODO: check endianness */

typedef struct __attribute__((packed)) {
    uint16_t magic;
    uint16_t payload_len;
    uint32_t sequence;
    uint64_t sent_time_us;
    uint8_t payload[UDP_LATENCY_PAYLOAD_SIZE];
} udp_latency_packet_t;

#define UDP_LATENCY_HEADER_SIZE (sizeof(udp_latency_packet_t) - UDP_LATENCY_PAYLOAD_SIZE)

void udp_latency_board_initialize(const char *role_name, uint8_t mac_last, uint8_t ip_last);
int32_t udp_latency_open_socket(uint8_t socket_id, uint16_t port);
int32_t udp_latency_recv(uint8_t socket_id, uint8_t *buf, uint16_t buf_len, uint8_t *peer_ip, uint16_t *peer_port);
bool udp_latency_ip_equal(const uint8_t *left, const uint8_t *right);
void udp_latency_print_ip_port(const uint8_t *ip, uint16_t port);

#endif /* _WIZCHIP_UDP_LATENCY_COMMON_H_ */
