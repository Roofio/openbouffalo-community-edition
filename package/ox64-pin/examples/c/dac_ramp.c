/* Ramp the DAC on header pin 29 (GPIO11) from 0.2 V to 1.8 V. */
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
	int status = 0;
	struct timespec delay = { 0, 200000000 };

	signal(SIGINT, stop);
	signal(SIGTERM, stop);
	while (running && !status) {
		for (int mv = 200; mv <= 1800 && running; mv += 100) {
			if (dacWriteMillivolts(mv) < 0) {
				perror("DAC on header pin 29");
				status = 1;
				break;
			}
			printf("DAC: %d mV\n", mv);
			nanosleep(&delay, NULL);
		}
	}
	if (dacOff() < 0) {
		perror("dacOff");
		status = 1;
	}
	ox64PinEnd();
	return status;
}
