#include <stdio.h>
#include <string.h>

#include "port_common.h"

#include "socket.h"
#include "wizchip_conf.h"
#include "wizchip_spi.h"

#include "wizchip_udp_throughput_common.h"

static void udp_throughput_configure_phy(void);
static bool udp_throughput_wait_for_link(uint32_t timeout_ms);
static bool udp_throughput_is_link_on(void);
static void udp_throughput_print_phy_status(void);
static void udp_throughput_print_link_down_hint(void);

void udp_throughput_board_initialize(const char *role_name, uint8_t mac_last, uint8_t ip_last) {
    int retval;
    wiz_NetInfo net_info = {
        .mac = {0x00, 0x08, 0xDC, 0x55, 0x20, mac_last}, // MAC address
        .ip = {192, 168, 11, ip_last},                   // IP address
        .sn = {255, 255, 255, 0},                        // Subnet Mask
        .gw = {192, 168, 11, 1},                         // Gateway
        .dns = {8, 8, 8, 8},                             // DNS server
#if _WIZCHIP_ > W5500
        .lla = {
            0xfe, 0x80, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00,
            0x02, 0x08, 0xdc, 0xff,
            0xfe, 0x55, 0x20, mac_last
        },             // Link Local Address
        .gua = {
            0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00
        },             // Global Unicast Address
        .sn6 = {
            0xff, 0xff, 0xff, 0xff,
            0xff, 0xff, 0xff, 0xff,
            0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00
        },             // IPv6 Prefix
        .gw6 = {
            0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00
        },             // Gateway IPv6 Address
        .dns6 = {
            0x20, 0x01, 0x48, 0x60,
            0x48, 0x60, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x88, 0x88
        },             // DNS6 server
        .ipmode = NETINFO_STATIC_ALL
#else
        .dhcp = NETINFO_STATIC
#endif
    };

    stdio_init_all();
    sleep_ms(3000);

    printf("\r\n UDP throughput %s example boot\r\n", role_name);
    printf(" 1/7 Initialize WIZchip SPI\r\n");
    wizchip_spi_initialize();

    printf(" 2/7 Initialize critical section\r\n");
    wizchip_cris_initialize();

    printf(" 3/7 Reset WIZchip\r\n");
    wizchip_reset();

    printf(" 4/7 Initialize WIZchip register callbacks and memory\r\n");
    retval = wizchip_initialize_with_timeout(0);
    if ((retval != 0) && (retval != -2)) {
        printf(" WIZchip initialize failed: %d\r\n", retval);
        while (1) {
            sleep_ms(1000);
        }
    }

    printf(" 5/7 Check WIZchip version\r\n");
    wizchip_check();

    printf(" 6/7 Configure and wait PHY link up to %u ms\r\n", UDP_THROUGHPUT_LINK_TIMEOUT_MS);
    udp_throughput_configure_phy();
    udp_throughput_print_phy_status();

    while (!udp_throughput_wait_for_link(UDP_THROUGHPUT_LINK_TIMEOUT_MS)) {
        printf(" PHY link is still DOWN. Retrying PHY auto-negotiation...\r\n");
        udp_throughput_print_link_down_hint();
        udp_throughput_configure_phy();
        udp_throughput_print_phy_status();
    }

    printf(" PHY link is UP\r\n");
    udp_throughput_print_phy_status();
    printf(" 7/7 Apply network configuration\r\n");

    network_initialize(net_info);
    print_network_information(net_info);
}

int32_t udp_throughput_open_socket(uint8_t socket_id, uint16_t port) {
    int32_t retval;
    uint8_t status = getSn_SR(socket_id);

    if (status == SOCK_UDP) {
        return SOCK_OK;
    }

    if (status != SOCK_CLOSED) {
        close(socket_id);
    }

    retval = socket(socket_id, Sn_MR_UDP, port, 0x00);
    if (retval != socket_id) {
        return retval;
    }

    printf(" UDP socket %u opened on port %u\r\n", socket_id, port);

    return SOCK_OK;
}

int32_t udp_throughput_recv(uint8_t socket_id, uint8_t *buf, uint16_t buf_len, uint8_t *peer_ip, uint16_t *peer_port) {
    uint16_t size = getSn_RX_RSR(socket_id);

    if (size == 0) {
        return 0;
    }

    if (size > buf_len) {
        size = buf_len;
    }

    return recvfrom(socket_id, buf, size, peer_ip, peer_port);
}

bool udp_throughput_ip_equal(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, 4) == 0;
}

void udp_throughput_print_ip_port(const uint8_t *ip, uint16_t port) {
    printf("%u.%u.%u.%u:%u", ip[0], ip[1], ip[2], ip[3], port);
}

uint64_t udp_throughput_frame_bytes(uint64_t udp_payload_bytes, uint32_t packet_count) {
    return udp_payload_bytes + ((uint64_t)packet_count * UDP_THROUGHPUT_FRAME_OVERHEAD_SIZE);
}

void udp_throughput_print_bps(uint64_t bytes, uint64_t duration_us) {
    uint64_t bps = 0;

    if (duration_us > 0) {
        bps = (bytes * 8ULL * 1000000ULL) / duration_us;
    }

    printf("%llu bps", (unsigned long long)bps);
}

static void udp_throughput_configure_phy(void) {
#if (_WIZCHIP_ == W5500)
    wiz_PhyConf phyconf = {
        .by = PHY_CONFBY_SW,
        .mode = PHY_MODE_AUTONEGO,
        .speed = PHY_SPEED_100,
        .duplex = PHY_DUPLEX_FULL,
    };

    printf(" Force W5500 PHY to software auto-negotiation\r\n");
    wizphy_setphyconf(&phyconf);
    sleep_ms(1000);
#endif
}

static bool udp_throughput_wait_for_link(uint32_t timeout_ms) {
    uint32_t elapsed_ms = 0;

    while (elapsed_ms <= timeout_ms) {
        if (udp_throughput_is_link_on()) {
            return true;
        }

        printf(" PHY link is DOWN at %lu ms\r\n", (unsigned long)elapsed_ms);
        udp_throughput_print_phy_status();

        sleep_ms(UDP_THROUGHPUT_LINK_RETRY_INTERVAL_MS);
        elapsed_ms += UDP_THROUGHPUT_LINK_RETRY_INTERVAL_MS;
    }

    return false;
}

static bool udp_throughput_is_link_on(void) {
    return wizphy_getphylink() == PHY_LINK_ON;
}

static void udp_throughput_print_phy_status(void) {
#if _WIZCHIP_ == W5500
    uint8_t phycfgr = getPHYCFGR();
    uint8_t opmdc = phycfgr & PHYCFGR_OPMDC_ALLA;

    printf(" W5500 PHYCFGR=0x%02X, reset=%s, config=%s, opmdc=0x%02X, link=%s, speed=%s, duplex=%s\r\n",
           phycfgr,
           (phycfgr & 0x80) ? "released" : "asserted",
           (phycfgr & PHYCFGR_OPMD) ? "software" : "hardware",
           opmdc,
           (phycfgr & PHYCFGR_LNK_ON) ? "on" : "off",
           (phycfgr & PHYCFGR_SPD_100) ? "100M" : "10M",
           (phycfgr & PHYCFGR_DPX_FULL) ? "full" : "half");
#else
    wiz_PhyConf phyconf;

    wizphy_getphyconf(&phyconf);
    printf(" PHY link=%s, mode=%s, speed=%s, duplex=%s\r\n",
           udp_throughput_is_link_on() ? "on" : "off",
           phyconf.mode == PHY_MODE_AUTONEGO ? "auto" : "manual",
           phyconf.speed == PHY_SPEED_100 ? "100M" : "10M",
           phyconf.duplex == PHY_DUPLEX_FULL ? "full" : "half");
#endif
}

static void udp_throughput_print_link_down_hint(void) {
#if _WIZCHIP_ == W5500
    printf(" W5500 does not support Auto-MDIX. For direct W5500-to-W5500 wiring, use a crossover cable or put an Ethernet switch between the boards.\r\n");
#endif
}
