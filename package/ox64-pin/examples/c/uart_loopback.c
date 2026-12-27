#define _DEFAULT_SOURCE
/* UART2 loopback: connect header pin 4 (GPIO12, TX)
 * to header pin 5 (GPIO13, RX). UART2 is /dev/ttyS1. */
#include <ox64_pin.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

int main(void)
{
	int tx = ox64HeaderPinToGpio(4);
	int rx = ox64HeaderPinToGpio(5);
	const char message[] = "OX64 UART2 loopback";
	const size_t len = sizeof(message) - 1;
	char received[sizeof(message)] = { 0 };
	size_t got = 0;
	struct termios tty;
	int fd, status = 1;

	fd = open("/dev/ttyS1", O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0) {
		perror("/dev/ttyS1");
		return 1;
	}
	if (tcgetattr(fd, &tty) < 0) {
		perror("tcgetattr");
		goto out;
	}
	cfmakeraw(&tty);
	cfsetispeed(&tty, B115200);
	cfsetospeed(&tty, B115200);
	tty.c_cflag |= CLOCAL | CREAD;
	tty.c_cflag &= ~CRTSCTS;
	tty.c_cc[VMIN] = 0;
	tty.c_cc[VTIME] = 0;
	if (tcsetattr(fd, TCSANOW, &tty) < 0) {
		perror("tcsetattr");
		goto out;
	}
	if (pinMode(tx, PIN_UART2_TX) < 0 || pinMode(rx, PIN_UART2_RX) < 0) {
		perror("UART2 pins");
		goto release;
	}
	tcflush(fd, TCIOFLUSH);
	if (write(fd, message, len) != (ssize_t)len) {
		perror("UART write");
		goto release;
	}
	while (got < len) {
		struct pollfd p = { .fd = fd, .events = POLLIN };
		int ready = poll(&p, 1, 1000);
		ssize_t n;

		if (ready < 0 && errno == EINTR)
			continue;
		if (ready <= 0)
			break;
		n = read(fd, received + got, len - got);
		if (n > 0)
			got += (size_t)n;
		else if (n < 0 && errno != EAGAIN && errno != EINTR)
			break;
	}
	printf("sent:     %s\nreceived: %s\n", message, received);
	if (got == len && !memcmp(message, received, len)) {
		puts("PASS");
		status = 0;
	} else {
		puts("FAIL: check the wire between header pins 4 and 5");
	}
release:
	pinMode(tx, INPUT);
	pinMode(rx, INPUT);
out:
	close(fd);
	ox64PinEnd();
	return status;
}
