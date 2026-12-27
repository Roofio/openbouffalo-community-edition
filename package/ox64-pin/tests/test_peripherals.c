/* Host tests for header mapping, ADC, PWM and DAC using mock sysfs. */
#define _GNU_SOURCE
#include "ox64_pin.h"

#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

extern uint32_t sim_regs[0x1000 / 4];
extern int sim_busy[46];
extern int sim_values[46];
int sim_edge(int gpio, int rising);

#define IIO OX64_SYSFS_ROOT "/sys/bus/iio/devices"
#define ADC IIO "/iio:device3"
#define DAC IIO "/iio:device7"
#define PWM OX64_SYSFS_ROOT "/sys/class/pwm/pwmchip0"

static int checks, failures;

#define CHECK(cond) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		fprintf(stderr, "FAIL %s:%d: %s (errno=%d)\n", \
			__FILE__, __LINE__, #cond, errno); \
	} \
} while (0)

#define CHECK_ERR(expr, err) do { \
	errno = 0; \
	CHECK((expr) == -1 && errno == (err)); \
} while (0)

static void put(const char *dir, const char *name, const char *value)
{
	char path[512];
	FILE *f;

	snprintf(path, sizeof(path), "%s/%s", dir, name);
	f = fopen(path, "w");
	if (!f) {
		perror(path);
		exit(1);
	}
	fputs(value, f);
	fclose(f);
}

static long long get(const char *dir, const char *name)
{
	char path[512];
	long long value = -999;
	FILE *f;

	snprintf(path, sizeof(path), "%s/%s", dir, name);
	f = fopen(path, "r");
	if (f) {
		if (fscanf(f, "%lld", &value) != 1)
			value = -999;
		fclose(f);
	}
	return value;
}

static unsigned func(int gpio)
{
	return (sim_regs[0x8C4 / 4 + gpio] >> 8) & 0x1f;
}

static volatile int irq_count;
static void on_edge(int gpio, int edge, void *arg)
{
	(void)gpio;
	(void)edge;
	(void)arg;
	irq_count++;
}

int main(void)
{
	const int header[41] = { -1,
		14, 15, -1, 12, 13, 41, 40, -1, 33, 32, 21, 20, -1, 23, 22, 25, 24, -1,
		27, 26, 29, 28, -1, 31, 30, 7, 6, -1, 11, -1, 17, 16, -1, 18,
		-1, -1, -1, -1, -1, -1 };
	const int adc_gpio[] = {6, 11, 12, 13, 18, 40};
	const int adc_ch[] = {1, 3, 6, 7, 9, 5};
	char attr[32], dir[512];
	int i;

	for (i = 1; i <= 40; i++) {
		CHECK(ox64HeaderPinToGpio(i) == header[i]);
		if (header[i] >= 0)
			CHECK(ox64GpioToHeaderPin(header[i]) == i);
	}
	CHECK_ERR(ox64HeaderPinToGpio(0), EINVAL);
	CHECK_ERR(ox64HeaderPinToGpio(41), EINVAL);
	CHECK_ERR(ox64GpioToHeaderPin(-1), EINVAL);
	CHECK_ERR(ox64GpioToHeaderPin(0), EINVAL);
	CHECK_ERR(ox64GpioToHeaderPin(44), EINVAL);

	CHECK(ox64PinBegin() == 0);

	/* IIO devices are deliberately not numbered 0 and 1. */
	for (i = 0; i < 6; i++) {
		CHECK(ox64GpioToAdcChannel(adc_gpio[i]) == adc_ch[i]);
		snprintf(attr, sizeof(attr), "in_voltage%d_raw", adc_ch[i]);
		put(ADC, attr, "2048");
		CHECK(pinMode(adc_gpio[i], INPUT) == 0);
		CHECK(analogRead(adc_gpio[i]) == 2048);
		CHECK(func(adc_gpio[i]) == 10);
		CHECK(analogReadMillivolts(adc_gpio[i]) == 1600);
	}
	put(ADC, "in_voltage9_raw", "0");
	CHECK(analogRead(18) == 0);
	CHECK(analogReadMillivolts(18) == 0);
	put(ADC, "in_voltage9_raw", "4095");
	CHECK(analogRead(18) == 4095);
	CHECK(analogReadMillivolts(18) == 3199);
	put(ADC, "in_voltage9_raw", "4096");
	CHECK_ERR(analogRead(18), EIO);
	put(ADC, "in_voltage9_raw", "bad");
	CHECK_ERR(analogRead(18), EIO);
	put(ADC, "in_voltage9_raw", "100");
	put(ADC, "in_voltage_scale", "0");
	CHECK_ERR(analogReadMillivolts(18), EIO);
	put(ADC, "in_voltage_scale", "0.78125");
	CHECK_ERR(ox64GpioToAdcChannel(20), ENOTSUP);
	CHECK_ERR(analogRead(20), ENOTSUP);
	CHECK_ERR(analogRead(-1), ENOTSUP);

	/* PWM: all eight channels. */
	const int pwm_gpio[4] = {20, 21, 22, 23};
	for (int bank = 0; bank < 2; bank++) {
		for (i = 0; i < 4; i++) {
			int g = pwm_gpio[i], ch = bank * 4 + i;

			CHECK(ox64GpioToPwmChannel(g, bank) == ch);
			CHECK(ox64PwmSetBank(g, bank, 1000, 25.0) == 0);
			CHECK(func(g) == (unsigned)(16 + bank));
			snprintf(dir, sizeof(dir), PWM "/pwm%d", ch);
			CHECK(get(dir, "period") == 1000000);
			CHECK(get(dir, "duty_cycle") == 250000);
			CHECK(get(dir, "enable") == 1);
		}
		CHECK_ERR(ox64PwmSetBank(20, bank, 2000, 50), EBUSY);
		for (i = 0; i < 4; i++) {
			CHECK(ox64PwmStop(pwm_gpio[i]) == 0);
			CHECK(func(pwm_gpio[i]) == 11);
			snprintf(dir, sizeof(dir), PWM "/pwm%d", bank * 4 + i);
			CHECK(access(dir, F_OK) < 0);
		}
	}
	CHECK(ox64PwmStop(20) == 0); /* already stopped */
	CHECK(ox64PwmSet(20, 1000, 100) == 0);
	CHECK(get(PWM "/pwm0", "duty_cycle") == 1000000);
	CHECK(ox64PwmSet(20, 20000, 75) == 0);
	CHECK(get(PWM "/pwm0", "period") == 50000);
	CHECK(get(PWM "/pwm0", "duty_cycle") == 37500);
	CHECK(analogWrite(20, 0) == 0);
	CHECK(get(PWM "/pwm0", "period") == 1000000);
	CHECK(get(PWM "/pwm0", "duty_cycle") == 0);
	CHECK(analogWrite(20, 255) == 0);
	CHECK(get(PWM "/pwm0", "duty_cycle") == 1000000);
	CHECK(analogWrite(20, 128) == 0);
	CHECK(get(PWM "/pwm0", "duty_cycle") == 501961);

	/* Switching banks releases the previous channel. */
	CHECK(ox64PwmSetBank(20, 1, 500, 10) == 0);
	CHECK(access(PWM "/pwm0", F_OK) < 0);
	CHECK(get(PWM "/pwm4", "period") == 2000000);
	CHECK(ox64PwmStop(20) == 0);

	CHECK_ERR(ox64PwmSet(20, 0, 50), EINVAL);
	CHECK_ERR(ox64PwmSet(20, 40000001, 50), EINVAL);
	CHECK_ERR(ox64PwmSet(20, 1000, -1), EINVAL);
	CHECK_ERR(ox64PwmSet(20, 1000, 100.1), EINVAL);
	CHECK_ERR(ox64PwmSet(20, 1000, NAN), EINVAL);
	CHECK_ERR(ox64PwmSetBank(20, 2, 1000, 50), EINVAL);
	CHECK_ERR(analogWrite(20, -1), EINVAL);
	CHECK_ERR(analogWrite(20, 256), EINVAL);
	CHECK_ERR(ox64PwmSet(16, 1000, 50), EPERM);
	CHECK_ERR(ox64PwmStop(16), EPERM);
	sim_busy[20] = 1;
	CHECK_ERR(ox64PwmSet(20, 1000, 50), EBUSY);
	sim_busy[20] = 0;

	/* DAC shares header pin 29 (GPIO11) with ADC channel 3. */
	CHECK(pinMode(11, INPUT) == 0);
	CHECK(dacWrite(512) == 0);
	CHECK(func(11) == 10);
	CHECK(get(DAC, "out_voltage0_powerdown") == 0);
	CHECK(get(DAC, "out_voltage0_raw") == 512);
	CHECK(dacWrite(-5) == 0 && get(DAC, "out_voltage0_raw") == 0);
	CHECK(dacWrite(5000) == 0 && get(DAC, "out_voltage0_raw") == 1023);
	CHECK(dacWriteMillivolts(200) == 0 && get(DAC, "out_voltage0_raw") == 0);
	CHECK(dacWriteMillivolts(1000) == 0 && get(DAC, "out_voltage0_raw") == 512);
	CHECK(dacWriteMillivolts(1800) == 0 && get(DAC, "out_voltage0_raw") == 1023);
	CHECK(dacWriteMillivolts(0) == 0 && get(DAC, "out_voltage0_raw") == 0);
	CHECK(dacWriteMillivolts(3300) == 0 && get(DAC, "out_voltage0_raw") == 1023);
	CHECK(dacOff() == 0 && get(DAC, "out_voltage0_powerdown") == 1);
	CHECK(dacWrite(100) == 0);
	CHECK(analogRead(11) == 2048);
	CHECK(get(DAC, "out_voltage0_powerdown") == 1);

	/* GPIO and interrupt reads. */
	CHECK(pinMode(13, OUTPUT) == 0);
	CHECK(digitalWrite(13, 1) == 0);
	CHECK(digitalRead(13) == 1);
	CHECK(pinMode(13, INPUT_PULLUP) == 0);
	CHECK(attachInterrupt(13, on_edge, CHANGE, NULL) == 0);
	CHECK(sim_edge(13, 1) == 0);
	for (i = 0; i < 100 && !irq_count; i++)
		usleep(1000);
	CHECK(irq_count == 1);
	CHECK(ox64ReadInput(13) == 1);
	CHECK(detachInterrupt(13) == 0);
	/* The line must be reusable as soon as detachInterrupt() returns. */
	CHECK(pinMode(13, INPUT) == 0);
	for (i = 0; i < 20; i++) {
		CHECK(attachInterrupt(13, on_edge, CHANGE, NULL) == 0);
		CHECK(sim_edge(13, i & 1) == 0);
		usleep(2000);
		CHECK(detachInterrupt(13) == 0);
		CHECK(pinMode(13, OUTPUT) == 0);
		CHECK(pinMode(13, INPUT) == 0);
		CHECK(attachInterrupt(13, on_edge, RISING, NULL) == 0);
		CHECK(attachInterrupt(13, on_edge, CHANGE, NULL) == 0);
		CHECK(detachInterrupt(13) == 0);
		CHECK(pinMode(13, INPUT) == 0);
	}
	CHECK(ox64WaitForEdge(13, RISING, 0) == 0);

	/* Missing controllers. */
	CHECK(rename(ADC, IIO "/hidden-adc") == 0);
	CHECK_ERR(analogRead(18), ENODEV);
	CHECK(rename(IIO "/hidden-adc", ADC) == 0);
	CHECK(rename(DAC, IIO "/hidden-dac") == 0);
	CHECK_ERR(dacWrite(0), ENODEV);
	CHECK_ERR(dacOff(), ENODEV);
	CHECK(rename(IIO "/hidden-dac", DAC) == 0);
	CHECK(rename(PWM, PWM "-hidden") == 0);
	CHECK_ERR(ox64PwmSet(21, 1000, 50), ENODEV);
	CHECK(rename(PWM "-hidden", PWM) == 0);

	ox64PinEnd();
	printf("peripheral tests: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
