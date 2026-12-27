/* Read the ADC on header pin 34 (GPIO18). Input range: 0 to 3.2 V. */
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
	int input = ox64HeaderPinToGpio(34);
	int status = 0;
	struct timespec delay = { 0, 500000000 };

	signal(SIGINT, stop);
	signal(SIGTERM, stop);
	while (running) {
		int raw = analogRead(input);
		int mv = analogReadMillivolts(input);

		if (raw < 0 || mv < 0) {
			perror("ADC on header pin 34");
			status = 1;
			break;
		}
		printf("raw=%4d  voltage=%d mV\n", raw, mv);
		nanosleep(&delay, NULL);
	}
	ox64PinEnd();
	return status;
}
