# How to Test SPI Slave Message Example


## Step 1: Prepare software

The following software or tools are required for the SPI Slave Message example
test.

- A serial terminal program, such as Tera Term
- An SPI master device, such as another microcontroller board or a USB-to-SPI
  adapter



## Step 2: Prepare hardware

1. Connect your Pico board to a desktop or laptop using a USB cable.

2. Connect the SPI master to the Pico SPI slave pins.

| Pico GPIO | SPI slave signal | Connect to SPI master |
|:----------|:-----------------|:----------------------|
| GPIO2     | SCK              | SCK                   |
| GPIO4     | RX               | MOSI / TX             |
| GPIO3     | TX               | MISO / RX             |
| GPIO5     | CSn              | CS / SS               |
| GND       | GND              | GND                   |

Use 3.3 V logic levels only. Do not connect 5 V SPI signals directly to the
Pico.



## Step 3: Setup SPI Slave Message Example

To test the SPI Slave Message example, minor settings can be changed in
`spi_slave_message.c` in the
`WIZnet-PICO-C/examples/spi/spi_slave/` directory.

1. Setup SPI speed.

```cpp
#define SPI_SPEED 1000000  // 1 MHz
```

2. Setup SPI pins.

```cpp
#define SPI_SCK_PIN 2
#define SPI_TX_PIN 3
#define SPI_RX_PIN 4
#define SPI_CSN_PIN 5
```

3. Setup SPI frame size.

```cpp
#define SPI_FRAME_SIZE 64
```

The SPI master should clock one full 64-byte transfer while keeping CS
asserted. If the payload is shorter than 64 bytes, pad the remaining bytes with
`0x00` or `0xFF`.

The example uses the Pico SDK default SPI format. Configure the SPI master for
8-bit transfers, SPI mode 0, and MSB-first bit order.



## Step 4: Build

1. After completing the SPI Slave Message example configuration, click `build`
   in the status bar at the bottom of Visual Studio Code or press the `F7`
   button on the keyboard to build.

2. When the build is completed, `spi_slave_message.uf2` is generated in the
   `WIZnet-PICO-C/build/examples/spi/spi_slave/` directory.



## Step 5: Upload and Run

### Windows

1. While pressing the BOOTSEL button of the Pico, power on the board. The USB
   mass storage device `RPI-RP2` or `RP2350` is automatically mounted.

2. Drag and drop `spi_slave_message.uf2` onto the USB mass storage device.

### Linux

1. While pressing the BOOTSEL button of the Pico, power on the board.

2. Check the block device name assigned to the Pico.

```sh
lsblk
```

3. Mount the Pico USB mass storage device. Replace `/dev/sdX1` with the device
   name shown by `lsblk`.

```sh
sudo mkdir -p /mnt/pico
sudo mount /dev/sdX1 /mnt/pico
```

4. Copy the UF2 file, sync, and unmount it.

```sh
sudo cp build/examples/spi/spi_slave/spi_slave_message.uf2 /mnt/pico/
sync
sudo umount /mnt/pico
```

### Run

1. Connect to the Pico USB serial COM port with a serial terminal.

2. Reset your board.

3. If the SPI Slave Message example starts normally, the serial terminal shows
   the SPI initialization message.

```cpp
SPI initialized at 1000000 Hz
```

4. Send a frame from the SPI master. For example, send `Hello, world!` and
   pad the rest of the 64-byte frame with `0x00`.

5. If the frame is received normally, the serial terminal shows the received
   length, ASCII payload, and HEX payload.

```cpp
Frame received: 13 bytes
ASCII: "Hello, world!"
HEX  : 48 65 6C 6C 6F 2C 20 77 6F 72 6C 64 21
```
