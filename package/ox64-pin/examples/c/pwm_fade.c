/* Fade an LED on header pin 12 (GPIO20), PWM channel 0, at 1 kHz. */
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
	int duty = 0, step = 5, status = 0;
	struct timespec delay = { 0, 30000000 };

	signal(SIGINT, stop);
	signal(SIGTERM, stop);
	while (running) {
		if (ox64PwmSet(led, 1000, duty) < 0) {
			perror("PWM on header pin 12");
			status = 1;
			break;
		}
		nanosleep(&delay, NULL);
		duty += step;
		if (duty >= 100 || duty <= 0)
			step = -step;
	}
	ox64PwmStop(led);
	ox64PinEnd();
	return status;
}
