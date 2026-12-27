/* Count button presses between header pin 5 (GPIO13) and pin 28 (GND). */
#define _POSIX_C_SOURCE 200809L
#include <ox64_pin.h>
#include <signal.h>
#include <stdio.h>
#include <time.h>

static volatile sig_atomic_t running = 1;
static volatile sig_atomic_t presses;

static void stop(int sig)
{
	(void)sig;
	running = 0;
}

/* Runs in the library's interrupt thread. */
static void pressed(int gpio, int edge, void *arg)
{
	(void)gpio;
	(void)edge;
	(void)arg;
	presses++;
}

int main(void)
{
	int button = ox64HeaderPinToGpio(5);
	int seen = 0;
	struct timespec delay = { 0, 20000000 };

	signal(SIGINT, stop);
	signal(SIGTERM, stop);
	if (pinMode(button, INPUT_PULLUP) < 0 ||
	    attachInterrupt(button, pressed, FALLING, NULL) < 0) {
		perror("header pin 5");
		ox64PinEnd();
		return 1;
	}
	puts("Waiting for button presses; press Ctrl+C to stop.");
	while (running) {
		int count = presses;

		if (count != seen) {
			seen = count;
			printf("Button on header pin 5: %d falling edge(s)\n", count);
			fflush(stdout);
		}
		nanosleep(&delay, NULL);
	}
	detachInterrupt(button);
	ox64PinEnd();
	return 0;
}
