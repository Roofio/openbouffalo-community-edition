/* Included by ox64_pin.c: header mapping, ADC, PWM and DAC helpers. */

#define PWM_CHIP OX64_SYSFS_ROOT "/sys/class/pwm/pwmchip0"

/* GPIO number for header pins 1..40, -1 if the pin is not a GPIO */
static const int header_gpio[41] = { -1,
	14, 15, -1, 12, 13, 41, 40, -1, 33, 32, 21, 20, -1, 23, 22, 25, 24, -1,
	27, 26, 29, 28, -1, 31, 30, 7, 6, -1, 11, -1, 17, 16, -1, 18,
	-1, -1, -1, -1, -1, -1 };

static int fail(int error)
{
	errno = error;
	return -1;
}

int ox64HeaderPinToGpio(int header_pin)
{
	if (header_pin < 1 || header_pin > 40 || header_gpio[header_pin] < 0)
		return fail(EINVAL);
	return header_gpio[header_pin];
}

int ox64GpioToHeaderPin(int gpio)
{
	int p;

	if (gpio >= 0 && gpio <= 43)
		for (p = 1; p <= 40; p++)
			if (header_gpio[p] == gpio)
				return p;
	return fail(EINVAL);
}

static int sys_read(const char *dir, const char *attr, char *buf, size_t size)
{
	char path[512];
	FILE *f;
	int ret = 0, saved;

	if (snprintf(path, sizeof(path), "%s/%s", dir, attr) >= (int)sizeof(path))
		return fail(ENAMETOOLONG);
	f = fopen(path, "r");
	if (!f)
		return -1;
	if (!fgets(buf, (int)size, f)) {
		ret = -1;
		saved = ferror(f) && errno ? errno : EIO;
	}
	fclose(f);
	if (ret)
		errno = saved;
	else
		buf[strcspn(buf, "\n")] = 0;
	return ret;
}

static int sys_write(const char *dir, const char *attr, unsigned long long value)
{
	char path[512];
	FILE *f;
	int ret = 0, saved = 0;

	if (snprintf(path, sizeof(path), "%s/%s", dir, attr) >= (int)sizeof(path))
		return fail(ENAMETOOLONG);
	f = fopen(path, "w");
	if (!f)
		return -1;
	if (fprintf(f, "%llu\n", value) < 0) {
		ret = -1;
		saved = errno ? errno : EIO;
	}
	if (fclose(f) < 0 && !ret) {
		ret = -1;
		saved = errno;
	}
	if (ret)
		errno = saved;
	return ret;
}

static int sys_number(const char *dir, const char *attr, double *value)
{
	char buf[128], *end;
	double v;

	if (sys_read(dir, attr, buf, sizeof(buf)) < 0)
		return -1;
	errno = 0;
	v = strtod(buf, &end);
	if (errno || end == buf || *end || !isfinite(v))
		return fail(EIO);
	*value = v;
	return 0;
}

static int find_iio(const char *wanted, char *dir, size_t size)
{
	DIR *d = opendir(OX64_IIO_DIR);
	struct dirent *ent;
	int ret = -1;

	if (!d) {
		if (errno == ENOENT)
			errno = ENODEV;
		return -1;
	}
	while ((ent = readdir(d)) != NULL) {
		char path[512], name[64];

		if (strncmp(ent->d_name, "iio:device", 10))
			continue;
		if (snprintf(path, sizeof(path), "%s/%s", OX64_IIO_DIR,
			     ent->d_name) >= (int)sizeof(path))
			continue;
		if (sys_read(path, "name", name, sizeof(name)) < 0 ||
		    strcmp(name, wanted))
			continue;
		if (snprintf(dir, size, "%s", path) >= (int)size) {
			closedir(d);
			return fail(ENAMETOOLONG);
		}
		ret = 0;
		break;
	}
	closedir(d);
	return ret < 0 ? fail(ENODEV) : 0;
}

static int check_pin(int gpio, unsigned func)
{
	if (gpio < 0 || gpio >= GPIO_COUNT || supported[gpio] == 0)
		return fail(EINVAL);
	if (reserved(gpio))
		return fail(EPERM);
	if (!(supported[gpio] & (1U << func)))
		return fail(ENOTSUP);
	return 0;
}

int ox64GpioToAdcChannel(int gpio)
{
	switch (gpio) {
	case 6: return 1;
	case 11: return 3;
	case 12: return 6;
	case 13: return 7;
	case 18: return 9;
	case 40: return 5;
	default: return fail(ENOTSUP);
	}
}

static int adc_read(int gpio, char *dev, size_t size)
{
	char attr[32];
	double raw;
	int ch = ox64GpioToAdcChannel(gpio), func;

	if (ch < 0 || check_pin(gpio, FUNC_ANALOG) < 0)
		return -1;
	if (find_iio("bl808-gpadc", dev, size) < 0)
		return -1;
	func = ox64PinFunction(gpio, NULL);
	if (func < 0)
		return -1;
	/* GPIO11 is shared with the DAC; pinMode() turns the DAC off first. */
	if (func != FUNC_ANALOG || gpio == 11) {
		if (pinMode(gpio, PIN_ANALOG) < 0)
			return -1;
	}
	snprintf(attr, sizeof(attr), "in_voltage%d_raw", ch);
	if (sys_number(dev, attr, &raw) < 0)
		return -1;
	if (raw < 0 || raw > 4095 || raw != (int)raw)
		return fail(EIO);
	return (int)raw;
}

int analogRead(int gpio)
{
	char dev[512];

	return adc_read(gpio, dev, sizeof(dev));
}

int analogReadMillivolts(int gpio)
{
	char dev[512];
	double scale, mv;
	int raw = adc_read(gpio, dev, sizeof(dev));

	if (raw < 0 || sys_number(dev, "in_voltage_scale", &scale) < 0)
		return -1;
	mv = raw * scale;
	if (scale <= 0 || !isfinite(mv) || mv > 1000000)
		return fail(EIO);
	return (int)(mv + 0.5);
}

int ox64GpioToPwmChannel(int gpio, int bank)
{
	if (gpio < 0 || gpio > 43 || (bank != 0 && bank != 1))
		return fail(EINVAL);
	if (!(supported[gpio] & (1U << (FUNC_PWM0 + bank))))
		return fail(ENOTSUP);
	return bank * 4 + gpio % 4;
}

static void pwm_dir(int ch, char *dir, size_t size)
{
	snprintf(dir, size, "%s/pwm%d", PWM_CHIP, ch);
}

static int pwm_export(int ch)
{
	char dir[512];
	int i;

	pwm_dir(ch, dir, sizeof(dir));
	if (access(dir, F_OK) == 0)
		return 0;
	if (access(PWM_CHIP, F_OK) < 0)
		return fail(ENODEV);
	if (sys_write(PWM_CHIP, "export", (unsigned)ch) < 0 && errno != EBUSY)
		return -1;
	for (i = 0; i < 100; i++) {
		char path[544];

		snprintf(path, sizeof(path), "%s/period", dir);
		if (access(path, F_OK) == 0)
			return 0;
		usleep(1000);
	}
	return fail(ENODEV);
}

static int pwm_disable(int ch)
{
	char dir[512];

	pwm_dir(ch, dir, sizeof(dir));
	if (access(dir, F_OK) < 0)
		return 0;
	if (sys_write(dir, "enable", 0) < 0)
		return -1;
	return sys_write(PWM_CHIP, "unexport", (unsigned)ch);
}

/* The driver reports periods rounded to its clock ticks. */
static double pwm_tolerance(double period)
{
	unsigned long long ticks = (unsigned long long)(period * 0.04);
	unsigned long long div = (ticks + 65534) / 65535;

	if (div < 1)
		div = 1;
	return (double)div * 25.0 + 2.0;
}

int ox64PwmSetBank(int gpio, int bank, unsigned int freq_hz, double duty_percent)
{
	char dir[512], other_dir[512];
	unsigned long long period, duty;
	int ch = ox64GpioToPwmChannel(gpio, bank), func, other;

	if (ch < 0)
		return -1;
	if (freq_hz == 0 || freq_hz > 40000000 || !isfinite(duty_percent) ||
	    duty_percent < 0 || duty_percent > 100)
		return fail(EINVAL);
	if (check_pin(gpio, FUNC_PWM0 + (unsigned)bank) < 0)
		return -1;

	period = (1000000000ULL + freq_hz / 2) / freq_hz;
	duty = (unsigned long long)((double)period * duty_percent / 100.0 + 0.5);

	/* All four channels in a bank share one frequency. */
	for (other = bank * 4; other < bank * 4 + 4; other++) {
		double enabled, old;

		if (other == ch)
			continue;
		pwm_dir(other, other_dir, sizeof(other_dir));
		if (access(other_dir, F_OK) < 0)
			continue;
		if (sys_number(other_dir, "enable", &enabled) < 0)
			return -1;
		if (!enabled)
			continue;
		if (sys_number(other_dir, "period", &old) < 0)
			return -1;
		if (old > 0) {
			double diff = old - (double)period;

			if (diff < 0)
				diff = -diff;
			if (diff > pwm_tolerance((double)period))
				return fail(EBUSY);
		}
	}

	func = ox64PinFunction(gpio, NULL);
	if (func < 0)
		return -1;
	if (func != FUNC_PWM0 + bank) {
		if (pinMode(gpio, bank ? PIN_PWM1 : PIN_PWM0) < 0)
			return -1;
		if (func == FUNC_PWM0 || func == FUNC_PWM1) {
			if (pwm_disable((func - FUNC_PWM0) * 4 + gpio % 4) < 0)
				return -1;
		}
	}
	if (pwm_export(ch) < 0)
		return -1;

	pwm_dir(ch, dir, sizeof(dir));
	{
		double old_period = 0, old_duty = 0;

		if (sys_number(dir, "period", &old_period) < 0 ||
		    sys_number(dir, "duty_cycle", &old_duty) < 0)
			return -1;
		/* Duty cycle may never exceed the period. */
		if (old_duty > (double)period &&
		    sys_write(dir, "duty_cycle", 0) < 0)
			return -1;
		if (old_period != (double)period &&
		    sys_write(dir, "period", period) < 0)
			return -1;
	}
	if (sys_write(dir, "duty_cycle", duty) < 0)
		return -1;
	return sys_write(dir, "enable", 1);
}

int ox64PwmSet(int gpio, unsigned int freq_hz, double duty_percent)
{
	return ox64PwmSetBank(gpio, 0, freq_hz, duty_percent);
}

int analogWrite(int gpio, int duty_0_to_255)
{
	if (duty_0_to_255 < 0 || duty_0_to_255 > 255)
		return fail(EINVAL);
	return ox64PwmSet(gpio, 1000, duty_0_to_255 * 100.0 / 255.0);
}

int ox64PwmStop(int gpio)
{
	int func;

	if (gpio < 0 || gpio > 43)
		return fail(EINVAL);
	if (reserved(gpio))
		return fail(EPERM);
	func = ox64PinFunction(gpio, NULL);
	if (func < 0)
		return -1;
	if (func != FUNC_PWM0 && func != FUNC_PWM1)
		return 0;
	if (pwm_disable((func - FUNC_PWM0) * 4 + gpio % 4) < 0)
		return -1;
	return pinMode(gpio, INPUT);
}

int dacWrite(int value_0_to_1023)
{
	char dev[512];
	int func;

	if (value_0_to_1023 < 0)
		value_0_to_1023 = 0;
	if (value_0_to_1023 > 1023)
		value_0_to_1023 = 1023;
	if (find_iio("bl808-gpdac", dev, sizeof(dev)) < 0)
		return -1;
	func = ox64PinFunction(11, NULL);
	if (func < 0)
		return -1;
	if (func != FUNC_ANALOG && pinMode(11, PIN_DAC) < 0)
		return -1;
	if (sys_write(dev, "out_voltage0_powerdown", 0) < 0)
		return -1;
	return sys_write(dev, "out_voltage0_raw", (unsigned)value_0_to_1023);
}

int dacWriteMillivolts(int mv)
{
	char dev[512];
	double scale, offset, raw;

	if (find_iio("bl808-gpdac", dev, sizeof(dev)) < 0)
		return -1;
	if (sys_number(dev, "out_voltage0_scale", &scale) < 0 ||
	    sys_number(dev, "out_voltage0_offset", &offset) < 0)
		return -1;
	if (scale <= 0)
		return fail(EIO);
	/* millivolts = (raw + offset) * scale, nominally 200..1800 mV */
	raw = (double)mv / scale - offset;
	if (raw <= 0)
		return dacWrite(0);
	if (raw >= 1023)
		return dacWrite(1023);
	return dacWrite((int)(raw + 0.5));
}

int dacOff(void)
{
	char dev[512];

	if (find_iio("bl808-gpdac", dev, sizeof(dev)) < 0)
		return -1;
	return sys_write(dev, "out_voltage0_powerdown", 1);
}

/* Read an input pin, including while an interrupt is attached to it. */
int ox64ReadInput(int gpio)
{
	struct gpio_v2_line_values vals;
	int ret = 0, saved = 0;

	if (gpio < 0 || gpio >= GPIO_COUNT)
		return fail(EINVAL);
	pthread_mutex_lock(&irq_lock);
	if (glb && irq[gpio].fd >= 0) {
		memset(&vals, 0, sizeof(vals));
		vals.mask = 1;
		if (ioctl(irq[gpio].fd, GPIO_V2_LINE_GET_VALUES_IOCTL, &vals) < 0) {
			ret = -1;
			saved = errno;
		} else {
			ret = (vals.bits & 1) ? 1 : 0;
		}
		pthread_mutex_unlock(&irq_lock);
		if (ret < 0)
			errno = saved;
		return ret;
	}
	pthread_mutex_unlock(&irq_lock);
	return digitalRead(gpio);
}
