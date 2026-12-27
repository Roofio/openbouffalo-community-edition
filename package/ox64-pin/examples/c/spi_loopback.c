/* SPI1 loopback: connect header pin 21 (GPIO29, MOSI)
 * to header pin 25 (GPIO30, MISO). */
#include <ox64_pin.h>
#include <fcntl.h>
#include <linux/spi/spidev.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

int main(void)
{
	/* Header pins: CS, MOSI, MISO, SCLK */
	const int pins[] = { 22, 21, 25, 24 };
	const char tx[] = "OX64 SPI1 loopback";
	char rx[sizeof(tx)] = { 0 };
	uint8_t mode = SPI_MODE_0;
	struct spi_ioc_transfer transfer = {
		.tx_buf = (uintptr_t)tx,
		.rx_buf = (uintptr_t)rx,
		.len = sizeof(tx) - 1,
		.speed_hz = 1000000,
		.bits_per_word = 8
	};
	int fd, status = 1;

	for (size_t i = 0; i < sizeof(pins) / sizeof(pins[0]); i++) {
		if (pinMode(ox64HeaderPinToGpio(pins[i]), PIN_SPI1) < 0) {
			fprintf(stderr, "header pin %d: ", pins[i]);
			perror("SPI1");
			ox64PinEnd();
			return 1;
		}
	}
	fd = open("/dev/spidev1.0", O_RDWR | O_CLOEXEC);
	if (fd < 0) {
		perror("/dev/spidev1.0");
		ox64PinEnd();
		return 1;
	}
	if (ioctl(fd, SPI_IOC_WR_MODE, &mode) < 0 ||
	    ioctl(fd, SPI_IOC_MESSAGE(1), &transfer) != (int)transfer.len) {
		perror("SPI transfer");
	} else {
		printf("sent:     %s\nreceived: %s\n", tx, rx);
		if (!memcmp(tx, rx, transfer.len)) {
			puts("PASS");
			status = 0;
		} else {
			puts("FAIL: check the wire between header pins 21 and 25");
		}
	}
	close(fd);
	ox64PinEnd();
	return status;
}
