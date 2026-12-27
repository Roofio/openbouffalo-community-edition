/* Blink an LED on header pin 12 (GPIO20).
 * Connect the LED through a resistor to header pin 28 (GND). */
#define _POSIX_C_SOURCE 200809L
#include <ox64_pin.h>
#include <signal.h>
#include <stdio.h>
#include <time.h>

static volatile sig_atomic_t running = 1;

static void stop(int sig)
{
	(void)sig;
	running = 0;
}

int main(void)
{
	int led = ox64HeaderPinToGpio(12);
	int value = 0;
	struct timespec delay = { 0, 500000000 };

	signal(SIGINT, stop);
	signal(SIGTERM, stop);
	if (pinMode(led, OUTPUT) < 0) {
		perror("header pin 12");
		return 1;
	}
	while (running) {
		value = !value;
		if (digitalWrite(led, value) < 0) {
			perror("digitalWrite");
			ox64PinEnd();
			return 1;
		}
		nanosleep(&delay, NULL);
	}
	digitalWrite(led, 0);
	pinMode(led, INPUT);
	ox64PinEnd();
	return 0;
}
