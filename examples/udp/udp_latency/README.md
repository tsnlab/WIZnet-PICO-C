# How to Test UDP Latency Example

The UDP Latency example measures UDP round-trip latency between two WIZnet PICO
boards. Flash one board with the server firmware and the other board with the
client firmware.

The client sends timestamped UDP packets to the server. The server echoes each
packet back immediately. The client prints the round-trip time in microseconds,
and the server prints its packet receive-to-send processing time in
microseconds.



## Step 1: Prepare software

The following serial terminal program is required for the UDP Latency example
test. Download and install it from the link below.

- [**Tera Term**][link-tera_term]



## Step 2: Setup UDP Latency Example

To test the UDP Latency example, minor settings shall be done in code.

1. Setup network configuration in 'wizchip_udp_latency_common.h' and
   'wizchip_udp_latency_common.c' in
   'WIZnet-PICO-C/examples/udp/udp_latency/' directory.

Default settings are as follows:

| Role | Target | IP address | UDP port |
| --- | --- | --- | --- |
| Server | `wizchip_udp_latency_server` | `192.168.11.2` | `5000` |
| Client | `wizchip_udp_latency_client` | `192.168.11.3` | `5001` |

The client sends UDP latency packets to `192.168.11.2:5000`.

```cpp
#define UDP_LATENCY_SERVER_MAC_LAST 0x01
#define UDP_LATENCY_CLIENT_MAC_LAST 0x02
#define UDP_LATENCY_SERVER_IP_LAST 2
#define UDP_LATENCY_CLIENT_IP_LAST 3

#define PORT_UDP_LATENCY_SERVER 5000
#define PORT_UDP_LATENCY_CLIENT 5001
```

2. Setup UDP Latency test configuration in 'wizchip_udp_latency_common.h'.

```cpp
#define UDP_LATENCY_PAYLOAD_SIZE 1024

#define UDP_LATENCY_CLIENT_INTERVAL_MS 10
#define UDP_LATENCY_CLIENT_TIMEOUT_MS 1000
#define UDP_LATENCY_LINK_TIMEOUT_MS 10000
#define UDP_LATENCY_LINK_RETRY_INTERVAL_MS 500
#define UDP_LATENCY_TEST_COUNT 1010 /* 0: run forever */
```



## Step 3: Build

1. After completing the UDP Latency example configuration, click 'build' in the
   status bar at the bottom of Visual Studio Code or press the 'F7' button on
   the keyboard to build.

2. When the build is completed, 'wizchip_udp_latency_server.uf2' and
   'wizchip_udp_latency_client.uf2' are generated in
   'WIZnet-PICO-C/build/examples/udp/udp_latency' directory.



## Step 4: Upload and Run

1. While pressing the BOOTSEL button of the Pico, power on the server board.
   The USB mass storage 'RPI-RP2' or 'RP2350' is automatically mounted.

2. Drag and drop 'wizchip_udp_latency_server.uf2' onto the USB mass storage
   device 'RPI-RP2' or 'RP2350'.

3. Repeat the same process with 'wizchip_udp_latency_client.uf2' for the client
   board.

4. Connect to the serial COM ports of both boards with Tera Term.

5. Reset the server board first, then reset the client board.

6. If the UDP Latency server example works normally, you can see the network
   information and the UDP socket open message on the server terminal.

```text
UDP latency server example boot
...
Listening for UDP latency packets on port 5000
UDP socket 0 opened on port 5000
```

7. If the UDP Latency client example works normally, you can see the network
   information and the target server address on the client terminal.

```text
UDP latency client example boot
...
Sending UDP latency packets to 192.168.11.2:5000
```

8. The client terminal prints one round-trip time value per received response.
   The unit is microseconds.

```text
1350
1287
1295
```

9. If the client cannot receive a response before
   `UDP_LATENCY_CLIENT_TIMEOUT_MS`, it prints the following message.

```text
timeout
```



<!--
Link
-->

[link-tera_term]: https://osdn.net/projects/ttssh2/releases/
