#ifndef _WIZCHIP_UDP_THROUGHPUT_COMMON_H_
#define _WIZCHIP_UDP_THROUGHPUT_COMMON_H_

#include <stdbool.h>
#include <stdint.h>

/* Config */

#define UDP_THROUGHPUT_SERVER_MAC_LAST 0x11
#define UDP_THROUGHPUT_CLIENT_MAC_LAST 0x12
#define UDP_THROUGHPUT_SERVER_IP_LAST 2
#define UDP_THROUGHPUT_CLIENT_IP_LAST 3

#define PORT_UDP_THROUGHPUT_SERVER 5100
#define PORT_UDP_THROUGHPUT_CLIENT 5101

#define UDP_THROUGHPUT_PAYLOAD_SIZE 1024

/* Constants */

#define ETHERNET_BUF_MAX_SIZE (1024 * 2)

#define SOCKET_UDP_THROUGHPUT 0

#define UDP_THROUGHPUT_MAGIC 0x1337  /* TODO: check endianness */

#define UDP_THROUGHPUT_MIN_PAYLOAD_SIZE 64

#define UDP_THROUGHPUT_IPV4_HEADER_SIZE 20
#define UDP_THROUGHPUT_UDP_HEADER_SIZE 8
#define UDP_THROUGHPUT_ETHERNET_HEADER_SIZE 14
#define UDP_THROUGHPUT_ETHERNET_FCS_SIZE 4
#define UDP_THROUGHPUT_FRAME_OVERHEAD_SIZE \
    (UDP_THROUGHPUT_IPV4_HEADER_SIZE + UDP_THROUGHPUT_UDP_HEADER_SIZE + UDP_THROUGHPUT_ETHERNET_HEADER_SIZE + UDP_THROUGHPUT_ETHERNET_FCS_SIZE)

#define UDP_THROUGHPUT_DATAGRAM_SIZE (UDP_THROUGHPUT_PAYLOAD_SIZE - UDP_THROUGHPUT_FRAME_OVERHEAD_SIZE)

#define UDP_THROUGHPUT_TEST_DURATION_MS 60000
#define UDP_THROUGHPUT_CLIENT_START_DELAY_MS 3000
#define UDP_THROUGHPUT_CLIENT_REPORT_INTERVAL_MS 1000
#define UDP_THROUGHPUT_SERVER_REPORT_INTERVAL_MS 1000
#define UDP_THROUGHPUT_SEND_INTERVAL_US 0
#define UDP_THROUGHPUT_REPORT_TIMEOUT_MS 3000
#define UDP_THROUGHPUT_FINISH_RETRY_COUNT 5
#define UDP_THROUGHPUT_FINISH_RETRY_INTERVAL_MS 100
#define UDP_THROUGHPUT_LINK_TIMEOUT_MS 10000
#define UDP_THROUGHPUT_LINK_RETRY_INTERVAL_MS 500

enum PerfType {
    UDP_THROUGHPUT_PACKET_TYPE_DATA = 1,
    UDP_THROUGHPUT_PACKET_TYPE_FINISH = 2,
    UDP_THROUGHPUT_PACKET_TYPE_REPORT = 3,
};

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint16_t type;
    uint32_t test_id;
    uint32_t sequence;
} udp_throughput_header_t;

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint16_t type;
    uint32_t test_id;
    uint32_t last_sequence;
    uint64_t rx_bytes;
    uint64_t rx_payload_bytes;
    uint64_t duration_us;
    uint32_t rx_packets;
    uint32_t missing_packets;
    uint32_t out_of_order_packets;
} udp_throughput_report_t;

#define UDP_THROUGHPUT_HEADER_SIZE ((uint16_t)sizeof(udp_throughput_header_t))

void udp_throughput_board_initialize(const char *role_name, uint8_t mac_last, uint8_t ip_last);
int32_t udp_throughput_open_socket(uint8_t socket_id, uint16_t port);
int32_t udp_throughput_recv(uint8_t socket_id, uint8_t *buf, uint16_t buf_len, uint8_t *peer_ip, uint16_t *peer_port);
bool udp_throughput_ip_equal(const uint8_t *left, const uint8_t *right);
void udp_throughput_print_ip_port(const uint8_t *ip, uint16_t port);
uint64_t udp_throughput_frame_bytes(uint64_t udp_payload_bytes, uint32_t packet_count);
void udp_throughput_print_bps(uint64_t bytes, uint64_t duration_us);

#endif /* _WIZCHIP_UDP_THROUGHPUT_COMMON_H_ */
