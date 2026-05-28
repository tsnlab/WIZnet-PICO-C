#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "port_common.h"

#include "socket.h"

#include "wizchip_udp_latency_common.h"

static uint8_t g_udp_buf[ETHERNET_BUF_MAX_SIZE] = {0};

static uint8_t g_server_ip[4] = {192, 168, 11, UDP_LATENCY_SERVER_IP_LAST};

static void udp_latency_run_client(void);
static void udp_latency_make_packet(udp_latency_packet_t *packet, uint32_t sequence);
static void udp_latency_flush_rx(uint8_t socket_id);
static bool udp_latency_wait_response(uint8_t socket_id, uint32_t sequence, uint64_t *rtt_us, int32_t *rx_len);
static void udp_latency_print_client_result(uint64_t rtt_us);

int main() {
    udp_latency_board_initialize("client", UDP_LATENCY_CLIENT_MAC_LAST, UDP_LATENCY_CLIENT_IP_LAST);
    udp_latency_run_client();

    while (1) {
        sleep_ms(1000);
    }
}

static void udp_latency_run_client(void) {
    uint32_t sequence = 0;

    printf(" Sending UDP latency packets to ");
    udp_latency_print_ip_port(g_server_ip, PORT_UDP_LATENCY_SERVER);
    printf("\r\n");

    while ((UDP_LATENCY_TEST_COUNT == 0) || (sequence < UDP_LATENCY_TEST_COUNT)) {
        int32_t retval = udp_latency_open_socket(SOCKET_UDP_LATENCY, PORT_UDP_LATENCY_CLIENT);
        if (retval != SOCK_OK) {
            printf(" socket open failed: %ld\r\n", retval);
            sleep_ms(1000);
            continue;
        }

        udp_latency_flush_rx(SOCKET_UDP_LATENCY);

        sequence++;

        udp_latency_packet_t packet;

        udp_latency_make_packet(&packet, sequence);
        memcpy(g_udp_buf, &packet, sizeof(packet));

        retval = sendto(SOCKET_UDP_LATENCY, g_udp_buf, sizeof(packet) - UDP_LATENCY_HEADER_SIZE, g_server_ip, PORT_UDP_LATENCY_SERVER);
        if (retval != (int32_t)(sizeof(packet) - UDP_LATENCY_HEADER_SIZE)) {
            printf("send error\r\n");
            sleep_ms(UDP_LATENCY_CLIENT_INTERVAL_MS);
            continue;
        }

        uint64_t rtt_us = 0;
        int32_t rx_len = 0;

        if (udp_latency_wait_response(SOCKET_UDP_LATENCY, sequence, &rtt_us, &rx_len)) {
            printf("%llu\r\n", rtt_us);
        } else {
            printf("timeout\r\n");
        }

        sleep_ms(UDP_LATENCY_CLIENT_INTERVAL_MS);
    }
}

static void udp_latency_make_packet(udp_latency_packet_t *packet, uint32_t sequence) {
    memset(packet, 0, sizeof(*packet));

    packet->magic = UDP_LATENCY_MAGIC;
    packet->payload_len = UDP_LATENCY_PAYLOAD_SIZE;
    packet->sequence = sequence;
    packet->sent_time_us = time_us_64();

    for (uint16_t i = 0; i < UDP_LATENCY_PAYLOAD_SIZE; i++) {
        packet->payload[i] = (uint8_t)(sequence + i);
    }
}

static void udp_latency_flush_rx(uint8_t socket_id) {
    uint8_t peer_ip[4];
    uint16_t peer_port;

    while (getSn_RX_RSR(socket_id) > 0) {
        (void)udp_latency_recv(socket_id, g_udp_buf, sizeof(g_udp_buf), peer_ip, &peer_port);
    }
}

static bool udp_latency_wait_response(uint8_t socket_id, uint32_t sequence, uint64_t *rtt_us, int32_t *rx_len) {
    uint64_t deadline_us = time_us_64() + ((uint64_t)UDP_LATENCY_CLIENT_TIMEOUT_MS * 1000);

    while (time_us_64() < deadline_us) {
        uint8_t peer_ip[4] = {0,};
        uint16_t peer_port = 0;
        int32_t retval = udp_latency_recv(socket_id, g_udp_buf, sizeof(g_udp_buf), peer_ip, &peer_port);

        if (retval < 0) {
            printf(" recvfrom failed: %ld\r\n", retval);
            return false;
        }

        if (retval == 0) {
            tight_loop_contents();
            continue;
        }

        if (!udp_latency_ip_equal(peer_ip, g_server_ip) || peer_port != PORT_UDP_LATENCY_SERVER) {
            continue;
        }

        if (retval < (int32_t)UDP_LATENCY_HEADER_SIZE) {
            continue;
        }

        udp_latency_packet_t packet;

        memset(&packet, 0, sizeof(packet));
        memcpy(&packet, g_udp_buf, retval > (int32_t)sizeof(packet) ? sizeof(packet) : (size_t)retval);

        if (packet.magic != UDP_LATENCY_MAGIC || packet.sequence != sequence) {
            continue;
        }

        *rtt_us = time_us_64() - packet.sent_time_us;
        *rx_len = retval;

        return true;
    }

    return false;
}
