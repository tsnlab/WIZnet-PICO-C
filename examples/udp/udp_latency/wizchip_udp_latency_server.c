#include <stdint.h>
#include <stdio.h>

#include "port_common.h"

#include "socket.h"

#include "wizchip_udp_latency_common.h"

static uint8_t g_udp_buf[ETHERNET_BUF_MAX_SIZE] = {0};

static void udp_latency_run_server(void);

int main() {
    udp_latency_board_initialize("server", UDP_LATENCY_SERVER_MAC_LAST, UDP_LATENCY_SERVER_IP_LAST);
    udp_latency_run_server();

    while (1) {
        sleep_ms(1000);
    }
}

static void udp_latency_run_server(void) {
    int32_t retval;

    printf(" Listening for UDP latency packets on port %u\r\n", PORT_UDP_LATENCY_SERVER);

    while (1) {
        retval = udp_latency_open_socket(SOCKET_UDP_LATENCY, PORT_UDP_LATENCY_SERVER);
        if (retval != SOCK_OK) {
            printf(" socket open failed: %ld\r\n", retval);
            sleep_ms(1000);
            continue;
        }

        uint8_t peer_ip[4] = {0,};
        uint16_t peer_port = 0;

        retval = udp_latency_recv(SOCKET_UDP_LATENCY, g_udp_buf, sizeof(g_udp_buf), peer_ip, &peer_port);
        if (retval < 0) {
            printf(" recvfrom failed: %ld\r\n", retval);
            close(SOCKET_UDP_LATENCY);
            sleep_ms(100);
            continue;
        }

        if (retval == 0) {
            tight_loop_contents();
            continue;
        }

        uint64_t recv_done_us = time_us_64();
        int32_t send_len = sendto(SOCKET_UDP_LATENCY, g_udp_buf, (uint16_t)retval, peer_ip, peer_port);
        uint64_t send_done_us = time_us_64();

        if (send_len != retval) {
            printf(" sendto failed: %ld\r\n", send_len);
            continue;
        }

        printf("%llu\r\n", send_done_us - recv_done_us);
    }
}
