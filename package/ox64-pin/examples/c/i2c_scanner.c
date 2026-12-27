/* Scan I2C2: header pin 27 (GPIO6, SCL), header pin 26 (GPIO7, SDA). */
#include <ox64_pin.h>
#include <fcntl.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>

int main(void)
{
	int scl = ox64HeaderPinToGpio(27);
	int sda = ox64HeaderPinToGpio(26);
	int fd, found = 0;

	if (pinMode(scl, PIN_I2C2) < 0 || pinMode(sda, PIN_I2C2) < 0) {
		perror("I2C2 pins");
		ox64PinEnd();
		return 1;
	}
	fd = open("/dev/i2c-2", O_RDWR | O_CLOEXEC);
	if (fd < 0) {
		perror("/dev/i2c-2");
		ox64PinEnd();
		return 1;
	}
	for (int addr = 0x03; addr <= 0x77; addr++) {
		union i2c_smbus_data data = { 0 };
		struct i2c_smbus_ioctl_data request = {
			.read_write = I2C_SMBUS_READ,
			.command = 0,
			.size = I2C_SMBUS_BYTE, /* BL808 has no SMBus Quick Write */
			.data = &data
		};

		if (ioctl(fd, I2C_SLAVE, addr) < 0)
			continue; /* address is held by a kernel driver */
		if (ioctl(fd, I2C_SMBUS, &request) >= 0) {
			printf("Found device at 0x%02x\n", addr);
			found++;
		}
	}
	printf("%d device(s) found\n", found);
	close(fd);
	ox64PinEnd();
	return 0;
}
