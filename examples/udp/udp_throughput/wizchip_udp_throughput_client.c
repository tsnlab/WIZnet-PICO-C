#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "port_common.h"

#include "socket.h"

#include "wizchip_udp_throughput_common.h"

static uint8_t g_udp_buf[ETHERNET_BUF_MAX_SIZE] = {0};

static uint8_t g_server_ip[4] = {192, 168, 11, UDP_THROUGHPUT_SERVER_IP_LAST};

static void udp_throughput_run_client(void);
static uint16_t udp_throughput_make_data_packet(uint32_t test_id, uint32_t sequence);
static uint16_t udp_throughput_make_control_packet(uint16_t type, uint32_t test_id, uint32_t sequence);
static void udp_throughput_flush_rx(uint8_t socket_id);
static bool udp_throughput_wait_report(uint8_t socket_id, uint32_t test_id, udp_throughput_report_t *report);
static void udp_throughput_print_tx_interval(uint64_t interval_bytes,
                                             uint32_t interval_packets,
                                             uint64_t interval_us);
static void udp_throughput_print_client_summary(uint64_t tx_bytes,
                                                uint64_t tx_payload_bytes,
                                                uint32_t tx_packets,
                                                uint32_t send_errors,
                                                uint64_t duration_us);
static void udp_throughput_print_report(const udp_throughput_report_t *report, uint32_t tx_packets);

int main() {
    udp_throughput_board_initialize("client", UDP_THROUGHPUT_CLIENT_MAC_LAST, UDP_THROUGHPUT_CLIENT_IP_LAST);
    udp_throughput_run_client();

    while (1) {
        sleep_ms(1000);
    }
}

static void udp_throughput_run_client(void) {
    int32_t retval;

    if (UDP_THROUGHPUT_PAYLOAD_SIZE < UDP_THROUGHPUT_MIN_PAYLOAD_SIZE ||
        UDP_THROUGHPUT_DATAGRAM_SIZE > sizeof(g_udp_buf) ||
        UDP_THROUGHPUT_DATAGRAM_SIZE < UDP_THROUGHPUT_HEADER_SIZE) {
        printf(" invalid UDP_THROUGHPUT_PAYLOAD_SIZE=%u, udp_payload=%u, header=%u\r\n",
               UDP_THROUGHPUT_PAYLOAD_SIZE,
               UDP_THROUGHPUT_DATAGRAM_SIZE,
               UDP_THROUGHPUT_HEADER_SIZE);
        return;
    }

#if UDP_THROUGHPUT_CLIENT_START_DELAY_MS > 0
    printf(" Waiting %u ms before starting UDP throughput test\r\n", UDP_THROUGHPUT_CLIENT_START_DELAY_MS);
    sleep_ms(UDP_THROUGHPUT_CLIENT_START_DELAY_MS);
#endif

    printf(" Sending UDP throughput packets to ");
    udp_throughput_print_ip_port(g_server_ip, PORT_UDP_THROUGHPUT_SERVER);
    printf(" for %u ms, frame=%u bytes, udp_payload=%u bytes\r\n",
           UDP_THROUGHPUT_TEST_DURATION_MS,
           UDP_THROUGHPUT_PAYLOAD_SIZE,
           UDP_THROUGHPUT_DATAGRAM_SIZE);

    while (1) {
        retval = udp_throughput_open_socket(SOCKET_UDP_THROUGHPUT, PORT_UDP_THROUGHPUT_CLIENT);
        if (retval == SOCK_OK) {
            break;
        }

        printf(" socket open failed: %ld\r\n", retval);
        sleep_ms(1000);
    }

    udp_throughput_flush_rx(SOCKET_UDP_THROUGHPUT);

    uint32_t test_id = (uint32_t)time_us_64();
    uint32_t sequence = 0;
    uint32_t send_errors = 0;
    uint64_t tx_bytes = 0;
    uint64_t tx_payload_bytes = 0;
    uint64_t interval_tx_bytes = 0;
    uint32_t interval_tx_packets = 0;
    uint64_t start_us = time_us_64();
    uint64_t interval_start_us = start_us;
    uint64_t deadline_us = start_us + ((uint64_t)UDP_THROUGHPUT_TEST_DURATION_MS * 1000ULL);

    while (time_us_64() < deadline_us) {

        uint32_t next_sequence = sequence + 1;
        uint16_t packet_len = udp_throughput_make_data_packet(test_id, next_sequence);

        retval = sendto(SOCKET_UDP_THROUGHPUT,
                        g_udp_buf,
                        packet_len,
                        g_server_ip,
                        PORT_UDP_THROUGHPUT_SERVER);

        if (retval == packet_len) {
            uint64_t frame_bytes = udp_throughput_frame_bytes(packet_len, 1);

            sequence = next_sequence;
            tx_bytes += frame_bytes;
            tx_payload_bytes += packet_len - UDP_THROUGHPUT_HEADER_SIZE;
            interval_tx_bytes += frame_bytes;
            interval_tx_packets++;
        } else {
            send_errors++;
            sleep_ms(1);
        }

        uint64_t now_us = time_us_64();
        uint64_t interval_us = now_us - interval_start_us;

        if (interval_us >= ((uint64_t)UDP_THROUGHPUT_CLIENT_REPORT_INTERVAL_MS * 1000ULL)) {
            udp_throughput_print_tx_interval(interval_tx_bytes, interval_tx_packets, interval_us);
            interval_start_us = now_us;
            interval_tx_bytes = 0;
            interval_tx_packets = 0;
        }
    }

    uint64_t duration_us = time_us_64() - start_us;

    if (duration_us == 0) {
        duration_us = 1;
    }

    udp_throughput_print_client_summary(tx_bytes, tx_payload_bytes, sequence, send_errors, duration_us);

    uint16_t finish_len = udp_throughput_make_control_packet(UDP_THROUGHPUT_PACKET_TYPE_FINISH, test_id, sequence);

    for (uint32_t retry = 0; retry < UDP_THROUGHPUT_FINISH_RETRY_COUNT; retry++) {
        (void)sendto(SOCKET_UDP_THROUGHPUT,
                     g_udp_buf,
                     finish_len,
                     g_server_ip,
                     PORT_UDP_THROUGHPUT_SERVER);
        sleep_ms(UDP_THROUGHPUT_FINISH_RETRY_INTERVAL_MS);
    }

    udp_throughput_report_t report;

    if (udp_throughput_wait_report(SOCKET_UDP_THROUGHPUT, test_id, &report)) {
        udp_throughput_print_report(&report, sequence);
    } else {
        printf("RX summary: report-timeout\r\n");
    }
}

static uint16_t udp_throughput_make_data_packet(uint32_t test_id, uint32_t sequence) {
    udp_throughput_header_t header;

    memset(&header, 0, sizeof(header));
    header.magic = UDP_THROUGHPUT_MAGIC;
    header.type = UDP_THROUGHPUT_PACKET_TYPE_DATA;
    header.test_id = test_id;
    header.sequence = sequence;

    memcpy(g_udp_buf, &header, sizeof(header));

    for (uint16_t i = UDP_THROUGHPUT_HEADER_SIZE; i < UDP_THROUGHPUT_DATAGRAM_SIZE; i++) {
        g_udp_buf[i] = (uint8_t)(sequence + i);
    }

    return UDP_THROUGHPUT_DATAGRAM_SIZE;
}

static uint16_t udp_throughput_make_control_packet(uint16_t type, uint32_t test_id, uint32_t sequence) {
    udp_throughput_header_t header;

    memset(&header, 0, sizeof(header));
    header.magic = UDP_THROUGHPUT_MAGIC;
    header.type = type;
    header.test_id = test_id;
    header.sequence = sequence;

    memcpy(g_udp_buf, &header, sizeof(header));

    return UDP_THROUGHPUT_HEADER_SIZE;
}

static void udp_throughput_flush_rx(uint8_t socket_id) {
    uint8_t peer_ip[4];
    uint16_t peer_port;

    while (getSn_RX_RSR(socket_id) > 0) {
        (void)udp_throughput_recv(socket_id, g_udp_buf, sizeof(g_udp_buf), peer_ip, &peer_port);
    }
}

static bool udp_throughput_wait_report(uint8_t socket_id, uint32_t test_id, udp_throughput_report_t *report) {
    uint64_t deadline_us = time_us_64() + ((uint64_t)UDP_THROUGHPUT_REPORT_TIMEOUT_MS * 1000ULL);

    while (time_us_64() < deadline_us) {
        uint8_t peer_ip[4] = {0,};
        uint16_t peer_port = 0;
        int32_t retval = udp_throughput_recv(socket_id, g_udp_buf, sizeof(g_udp_buf), peer_ip, &peer_port);

        if (retval < 0) {
            printf(" recvfrom failed: %ld\r\n", retval);
            return false;
        }

        if (retval == 0) {
            tight_loop_contents();
            continue;
        }

        if (!udp_throughput_ip_equal(peer_ip, g_server_ip) || peer_port != PORT_UDP_THROUGHPUT_SERVER) {
            continue;
        }

        if (retval < (int32_t)sizeof(*report)) {
            continue;
        }

        memset(report, 0, sizeof(*report));
        memcpy(report, g_udp_buf, sizeof(*report));

        if (report->magic != UDP_THROUGHPUT_MAGIC ||
            report->type != UDP_THROUGHPUT_PACKET_TYPE_REPORT ||
            report->test_id != test_id) {
            continue;
        }

        return true;
    }

    return false;
}

static void udp_throughput_print_tx_interval(uint64_t interval_bytes,
                                             uint32_t interval_packets,
                                             uint64_t interval_us) {
    printf("TX interval: ");
    udp_throughput_print_bps(interval_bytes, interval_us);
    printf(", packets=%lu, frame_bits=%llu\r\n",
           (unsigned long)interval_packets,
           (unsigned long long)(interval_bytes * 8ULL));
}

static void udp_throughput_print_client_summary(uint64_t tx_bytes,
                                                uint64_t tx_payload_bytes,
                                                uint32_t tx_packets,
                                                uint32_t send_errors,
                                                uint64_t duration_us) {
    printf("TX summary: ");
    udp_throughput_print_bps(tx_bytes, duration_us);
    printf(", packets=%lu, frame_bits=%llu, payload_bits=%llu, send_errors=%lu\r\n",
           (unsigned long)tx_packets,
           (unsigned long long)(tx_bytes * 8ULL),
           (unsigned long long)(tx_payload_bytes * 8ULL),
           (unsigned long)send_errors);
}

static void udp_throughput_print_report(const udp_throughput_report_t *report, uint32_t tx_packets) {
    uint32_t dropped_by_count = 0;

    if (tx_packets > report->rx_packets) {
        dropped_by_count = tx_packets - report->rx_packets;
    }

    printf("RX summary: ");
    udp_throughput_print_bps(report->rx_bytes, report->duration_us);
    printf(", packets=%lu/%lu, frame_bits=%llu, payload_bits=%llu, missing=%lu, out_of_order=%lu, dropped_by_count=%lu\r\n",
           (unsigned long)report->rx_packets,
           (unsigned long)tx_packets,
           (unsigned long long)(report->rx_bytes * 8ULL),
           (unsigned long long)(report->rx_payload_bytes * 8ULL),
           (unsigned long)report->missing_packets,
           (unsigned long)report->out_of_order_packets,
           (unsigned long)dropped_by_count);
}
