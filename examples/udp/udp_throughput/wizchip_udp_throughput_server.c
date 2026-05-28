#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "port_common.h"

#include "socket.h"

#include "wizchip_udp_throughput_common.h"

typedef struct {
    bool active;
    bool report_ready;
    uint32_t test_id;
    uint32_t expected_sequence;
    uint64_t start_us;
    uint64_t interval_start_us;
    uint64_t rx_bytes;
    uint64_t rx_payload_bytes;
    uint64_t interval_rx_bytes;
    uint32_t rx_packets;
    uint32_t missing_packets;
    uint32_t out_of_order_packets;
    uint32_t interval_rx_packets;
    uint32_t interval_missing_packets;
    uint32_t interval_out_of_order_packets;
    uint8_t peer_ip[4];
    uint16_t peer_port;
    udp_throughput_report_t last_report;
} udp_throughput_server_state_t;

static uint8_t g_udp_buf[ETHERNET_BUF_MAX_SIZE] = {0};

static void udp_throughput_run_server(void);
static bool udp_throughput_parse_header(int32_t rx_len, udp_throughput_header_t *header);
static void udp_throughput_start_test(udp_throughput_server_state_t *state,
                                      const udp_throughput_header_t *header,
                                      const uint8_t *peer_ip,
                                      uint16_t peer_port,
                                      uint64_t now_us);
static void udp_throughput_record_data(udp_throughput_server_state_t *state,
                                       const udp_throughput_header_t *header,
                                       int32_t rx_len,
                                       uint64_t now_us);
static void udp_throughput_maybe_print_interval(udp_throughput_server_state_t *state, uint64_t now_us);
static void udp_throughput_finish_test(udp_throughput_server_state_t *state, uint64_t now_us);
static void udp_throughput_send_report(const udp_throughput_server_state_t *state,
                                       const uint8_t *peer_ip,
                                       uint16_t peer_port);
static bool udp_throughput_is_same_peer(const udp_throughput_server_state_t *state,
                                        const uint8_t *peer_ip,
                                        uint16_t peer_port);
static void udp_throughput_print_server_summary(const udp_throughput_server_state_t *state, uint64_t duration_us);

int main() {
    udp_throughput_board_initialize("server", UDP_THROUGHPUT_SERVER_MAC_LAST, UDP_THROUGHPUT_SERVER_IP_LAST);
    udp_throughput_run_server();

    while (1) {
        sleep_ms(1000);
    }
}

static void udp_throughput_run_server(void) {
    int32_t retval;
    udp_throughput_server_state_t state;

    memset(&state, 0, sizeof(state));

    printf(" Listening for UDP throughput packets on port %u\r\n", PORT_UDP_THROUGHPUT_SERVER);

    while (1) {
        retval = udp_throughput_open_socket(SOCKET_UDP_THROUGHPUT, PORT_UDP_THROUGHPUT_SERVER);
        if (retval != SOCK_OK) {
            printf(" socket open failed: %ld\r\n", retval);
            sleep_ms(1000);
            continue;
        }

        uint8_t peer_ip[4] = {0,};
        uint16_t peer_port = 0;

        retval = udp_throughput_recv(SOCKET_UDP_THROUGHPUT, g_udp_buf, sizeof(g_udp_buf), peer_ip, &peer_port);
        if (retval < 0) {
            printf(" recvfrom failed: %ld\r\n", retval);
            close(SOCKET_UDP_THROUGHPUT);
            sleep_ms(100);
            continue;
        }

        if (retval == 0) {
            tight_loop_contents();
            continue;
        }

        udp_throughput_header_t header;

        if (!udp_throughput_parse_header(retval, &header)) {
            continue;
        }

        uint64_t now_us = time_us_64();

        if (header.type == UDP_THROUGHPUT_PACKET_TYPE_DATA) {
            if (!state.active ||
                state.test_id != header.test_id ||
                !udp_throughput_is_same_peer(&state, peer_ip, peer_port)) {
                udp_throughput_start_test(&state, &header, peer_ip, peer_port, now_us);
            }

            udp_throughput_record_data(&state, &header, retval, now_us);
            udp_throughput_maybe_print_interval(&state, now_us);
        } else if (header.type == UDP_THROUGHPUT_PACKET_TYPE_FINISH) {
            if (state.active &&
                state.test_id == header.test_id &&
                udp_throughput_is_same_peer(&state, peer_ip, peer_port)) {
                udp_throughput_finish_test(&state, now_us);
            }

            if (state.report_ready && state.test_id == header.test_id) {
                udp_throughput_send_report(&state, peer_ip, peer_port);
            }
        }
    }
}

static bool udp_throughput_parse_header(int32_t rx_len, udp_throughput_header_t *header) {
    if (rx_len < (int32_t)UDP_THROUGHPUT_HEADER_SIZE) {
        return false;
    }

    memset(header, 0, sizeof(*header));
    memcpy(header, g_udp_buf, sizeof(*header));

    if (header->magic != UDP_THROUGHPUT_MAGIC) {
        return false;
    }

    return true;
}

static void udp_throughput_start_test(udp_throughput_server_state_t *state,
                                      const udp_throughput_header_t *header,
                                      const uint8_t *peer_ip,
                                      uint16_t peer_port,
                                      uint64_t now_us) {
    memset(state, 0, sizeof(*state));

    state->active = true;
    state->test_id = header->test_id;
    state->expected_sequence = header->sequence;
    state->start_us = now_us;
    state->interval_start_us = state->start_us;
    memcpy(state->peer_ip, peer_ip, sizeof(state->peer_ip));
    state->peer_port = peer_port;

    printf(" UDP throughput test %u started from ", state->test_id);
    udp_throughput_print_ip_port(state->peer_ip, state->peer_port);
    printf("\r\n");
}

static void udp_throughput_record_data(udp_throughput_server_state_t *state,
                                       const udp_throughput_header_t *header,
                                       int32_t rx_len,
                                       uint64_t now_us) {
    uint32_t missing_packets = 0;

    if (header->sequence >= state->expected_sequence) {
        missing_packets = header->sequence - state->expected_sequence;
        state->expected_sequence = header->sequence + 1;
    } else {
        state->out_of_order_packets++;
        state->interval_out_of_order_packets++;
    }

    state->rx_packets++;
    state->interval_rx_packets++;
    uint64_t frame_bytes = udp_throughput_frame_bytes((uint64_t)rx_len, 1);

    state->rx_bytes += frame_bytes;
    state->rx_payload_bytes += (uint64_t)(rx_len - (int32_t)UDP_THROUGHPUT_HEADER_SIZE);
    state->interval_rx_bytes += frame_bytes;
    state->missing_packets += missing_packets;
    state->interval_missing_packets += missing_packets;

    if (state->start_us == 0) {
        state->start_us = now_us;
    }
}

static void udp_throughput_maybe_print_interval(udp_throughput_server_state_t *state, uint64_t now_us) {
    uint64_t interval_us = now_us - state->interval_start_us;

    if (interval_us < ((uint64_t)UDP_THROUGHPUT_SERVER_REPORT_INTERVAL_MS * 1000ULL)) {
        return;
    }

    printf("%llu\t%u\r\n", state->interval_rx_bytes * 8ULL, state->interval_rx_packets);

    state->interval_start_us = now_us;
    state->interval_rx_bytes = 0;
    state->interval_rx_packets = 0;
    state->interval_missing_packets = 0;
    state->interval_out_of_order_packets = 0;
}

static void udp_throughput_finish_test(udp_throughput_server_state_t *state, uint64_t now_us) {
    uint64_t duration_us = now_us - state->start_us;

    if (duration_us == 0) {
        duration_us = 1;
    }

    udp_throughput_print_server_summary(state, duration_us);

    memset(&state->last_report, 0, sizeof(state->last_report));
    state->last_report.magic = UDP_THROUGHPUT_MAGIC;
    state->last_report.type = UDP_THROUGHPUT_PACKET_TYPE_REPORT;
    state->last_report.test_id = state->test_id;
    state->last_report.last_sequence = state->expected_sequence > 0 ? state->expected_sequence - 1 : 0;
    state->last_report.rx_bytes = state->rx_bytes;
    state->last_report.rx_payload_bytes = state->rx_payload_bytes;
    state->last_report.duration_us = duration_us;
    state->last_report.rx_packets = state->rx_packets;
    state->last_report.missing_packets = state->missing_packets;
    state->last_report.out_of_order_packets = state->out_of_order_packets;

    state->active = false;
    state->report_ready = true;
}

static void udp_throughput_send_report(const udp_throughput_server_state_t *state,
                                       const uint8_t *peer_ip,
                                       uint16_t peer_port) {
    memcpy(g_udp_buf, &state->last_report, sizeof(state->last_report));

    int32_t send_len = sendto(SOCKET_UDP_THROUGHPUT,
                              g_udp_buf,
                              (uint16_t)sizeof(state->last_report),
                              (uint8_t *)peer_ip,
                              peer_port);

    if (send_len != (int32_t)sizeof(state->last_report)) {
        printf(" report sendto failed: %ld\r\n", send_len);
    }
}

static bool udp_throughput_is_same_peer(const udp_throughput_server_state_t *state,
                                        const uint8_t *peer_ip,
                                        uint16_t peer_port) {
    return udp_throughput_ip_equal(state->peer_ip, peer_ip) && state->peer_port == peer_port;
}

static void udp_throughput_print_server_summary(const udp_throughput_server_state_t *state, uint64_t duration_us) {
    printf("RX summary: ");
    udp_throughput_print_bps(state->rx_bytes, duration_us);
    printf(", packets=%u, frame_bits=%llu, payload_bits=%llu, missing=%u, out_of_order=%u\r\n",
           state->rx_packets,
           state->rx_bytes * 8ULL,
           state->rx_payload_bytes * 8ULL,
           state->missing_packets,
           state->out_of_order_packets);
}
