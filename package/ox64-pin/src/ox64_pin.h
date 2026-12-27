#ifndef OX64_PIN_H
#define OX64_PIN_H

/*
 * Arduino-style pin setup for Linux on the Pine64 Ox64. Run as root.
 *
 * The pin argument is the BL808 GPIO number, not the 40-pin header number.
 * Functions return 0 (or the value read) on success, or -1 with errno set:
 *   EPERM      pin is reserved (SD card, card detect, SPI NOR, console, unbonded)
 *   EBUSY      a Linux driver or another program holds the pin
 *   ENOTSUP    this pin cannot do that
 *   ENODEV     Linux has no driver for that controller (or it is not enabled)
 *   EADDRINUSE another pin already uses that signal; set it to INPUT first
 *
 * GPIO14/15 (header pins 1/2, flashing UART) can be selected after boot.
 * PIN_DAC is only available on GPIO11 (header pin 29). Selecting any other
 * mode for GPIO11 turns the DAC output off.
 *
 * pinMode/digitalWrite/digitalRead are not safe to call from several threads
 * or processes at once. Interrupt callbacks run in a library thread.
 */

enum ox64_pin_mode {
	INPUT = 0,
	OUTPUT = 1,
	INPUT_PULLUP = 2,
	INPUT_PULLDOWN = 3,

	PIN_SDH = 10, PIN_SPI0 = 11, PIN_FLASH = 12, PIN_I2S = 13, PIN_PDM = 14,
	PIN_I2C0 = 15, PIN_I2C1 = 16, PIN_EMAC = 18, PIN_CAM = 19,
	PIN_ANALOG = 20, PIN_DAC = 21, PIN_PWM0 = 26, PIN_PWM1 = 27,
	PIN_SPI1 = 28, PIN_I2C2 = 29, PIN_I2C3 = 30, PIN_MM_UART = 31,
	PIN_JTAG_LP = 35, PIN_JTAG_M0 = 36, PIN_JTAG_D0 = 37,

	PIN_UART0_RTS = 40, PIN_UART0_CTS, PIN_UART0_TX, PIN_UART0_RX,
	PIN_UART1_RTS, PIN_UART1_CTS, PIN_UART1_TX, PIN_UART1_RX,
	PIN_UART2_RTS, PIN_UART2_CTS, PIN_UART2_TX, PIN_UART2_RX
};

/* attachInterrupt() modes, and the edge reported to the callback */
enum ox64_pin_edge {
	RISING = 1,
	FALLING = 2,
	CHANGE = 3
};

int ox64PinBegin(void);
void ox64PinEnd(void);

int pinMode(int gpio, int mode);
int digitalWrite(int gpio, int value);
int digitalRead(int gpio);

/* Current hardware function number; *uart_sig is set when it is 7 (UART). */
int ox64PinFunction(int gpio, int *uart_sig);

/*
 * Call callback(gpio, edge, arg) from a library thread on each edge.
 * The pin is requested as an input; fails with EBUSY if something holds it.
 * One interrupt per pin; attaching again replaces the previous one.
 */
int attachInterrupt(int gpio, void (*callback)(int gpio, int edge, void *arg),
		    int mode, void *arg);
int detachInterrupt(int gpio);

/*
 * Block until an edge arrives on gpio, or timeout_ms passes (< 0: forever).
 * Returns RISING or FALLING, 0 on timeout, or -1 with errno set.
 */
int ox64WaitForEdge(int gpio, int mode, int timeout_ms);

#endif
