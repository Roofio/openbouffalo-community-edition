# Python and C SDK

Write programs for the Ox64 in Python, similar to MicroPython on a Raspberry Pi
Pico, or in C with Arduino-style functions. Run programs on the Ox64 as root.
The pins use 3.3 V logic. Power off the board before changing wiring.
See [Pins and peripherals](pins-and-peripherals.md) for the complete header table.

## Python quickstart

Python is included in the full image. Python pin numbers are **40-pin header
numbers**: Pin(12, Pin.OUT) uses header pin 12 (GPIO20).

~~~python
import time
from ox64 import Pin

with Pin(12, Pin.OUT) as led:
    led.on()
    time.sleep(1)
    led.off()
~~~

To use BL808 GPIO numbers instead:

~~~python
Pin(gpio=20, mode=Pin.OUT)
Pin.from_gpio(20, Pin.OUT)
~~~

PWM, ADC, and DAC accept the same gpio= argument and from_gpio() constructor.
Bus classes also have from_gpio() constructors. Use with blocks or call
deinit() / close() to release resources.

### Digital input and interrupts

~~~python
from ox64 import Pin

# Button between header pin 5 (GPIO13) and header pin 28 (GND)
with Pin(5, Pin.IN, Pin.PULL_UP) as button:
    print(button.value())
    edge = button.wait(Pin.IRQ_FALLING, timeout_ms=5000)  # 0 on timeout

    button.irq(lambda pin: print("pressed", pin.pin), Pin.IRQ_FALLING)
    # ...
    button.irq(None)  # remove the handler
~~~

Modes are Pin.IN and Pin.OUT. Input pulls are Pin.PULL_NONE, Pin.PULL_UP, and
Pin.PULL_DOWN. Edges are Pin.IRQ_RISING, Pin.IRQ_FALLING, and Pin.IRQ_BOTH.
Interrupt handlers run in a background thread. Output pins also support on(),
off(), and toggle().

### PWM, ADC and DAC

~~~python
from ox64 import PWM, ADC, DAC

with PWM(12, freq=1000, duty=25) as pwm:   # header pin 12 (GPIO20)
    pwm.duty(50)                          # 0..100 percent
    pwm.duty_u16(32768)                   # 0..65535
    pwm.freq(2000)

with PWM(10, bank=1) as pwm:              # header pin 10 (GPIO32), channel 4
    pwm.duty(75)

adc = ADC(34)                             # header pin 34 (GPIO18)
print(adc.read_raw(), adc.read_u16(), adc.read_mv(), adc.read_volts())

with DAC(29) as dac:                      # header pin 29 (GPIO11)
    dac.write_mv(1000)                    # range: 200..1800 mV
~~~

PWM bank 0 provides channels 0–3 and bank 1 provides channels 4–7. All active
channels in one bank must use the same frequency. The ADC input range is
0–3.2 V. Header pin 29 is shared by the DAC and ADC; reading its ADC turns the
DAC off.

### I2C and the SSD1306 OLED

| OLED | Ox64 header pin |
|---|---|
| VCC | Pin 36 (3.3 V) |
| GND | Pin 28 (GND) |
| SCL | Pin 27 (GPIO6) |
| SDA | Pin 26 (GPIO7) |

Check the labels on your OLED; the order of its connections varies.

~~~python
from ox64 import I2C
from ox64.ssd1306 import SSD1306

with I2C(2, scl=27, sda=26) as i2c:
    print([hex(a) for a in i2c.scan()])
    oled = SSD1306(i2c, width=128, height=64, addr=0x3C)
    oled.text("Hello Ox64!", 0, 0, scale=1)
    oled.show()
~~~

I2C(2) uses the pins already routed to I2C2. To move a bus to different pins,
release the old pins first, for example with ox64-pin set pin27 in.

I2C methods are scan(), writeto(), readfrom(), writeto_mem(), and readfrom_mem().
Register methods accept addrsize of 8, 16, 24, or 32.
The BL808 transfers at most 256 bytes at a time. Longer transfers are split
into separate transactions; register transfers advance the register address
for each chunk. Plain writeto() and readfrom() chunks do not resend a register
address.

### SPI

~~~python
from ox64 import SPI

# Header pins: 22 CS, 21 MOSI, 25 MISO, 24 SCLK
with SPI(1, cs=22, mosi=21, miso=25, sclk=24, speed_hz=1_000_000) as spi:
    received = spi.transfer(b"hello")
    spi.write(b"\x01\x02")
    data = spi.read(2)
~~~

### UART

~~~python
from ox64 import UART

# Header pin 4 (GPIO12, TX), header pin 5 (GPIO13, RX)
with UART(2, tx=4, rx=5, baudrate=115200, timeout=1.0) as uart:
    uart.write(b"hello\n")
    print(uart.read(6))
~~~

| BL808 UART | Linux device |
|---|---|
| UART0 | /dev/ttyS3 |
| UART1 | /dev/ttyS2 |
| UART2 | /dev/ttyS1 |
| UART3 (console) | /dev/ttyS0 |

UART3 is refused unless opened explicitly with device="/dev/ttyS0".
Pass rts= and cts= to enable hardware flow control. UART0 requires unloading
the Wi-Fi driver first; see [UART0](pins-and-peripherals.md#uart0-devttys3).
Timeouts are in seconds; None waits forever and 0 returns immediately.

## C quickstart

The C library keeps its existing API: **C pin arguments are BL808 GPIO numbers**.
Use ox64HeaderPinToGpio() to convert a header pin number.

~~~c
#include <stdio.h>
#include <ox64_pin.h>

int main(void)
{
    int led = ox64HeaderPinToGpio(12);    /* header pin 12 (GPIO20) */
    int input = ox64HeaderPinToGpio(34);  /* header pin 34 (GPIO18) */

    if (analogWrite(led, 128) < 0) {      /* about 50% PWM at 1 kHz */
        perror("PWM");
        return 1;
    }
    printf("ADC: %d mV\n", analogReadMillivolts(input));
    ox64PwmStop(led);
    ox64PinEnd();
    return 0;
}
~~~

| Function | Description |
|---|---|
| ox64HeaderPinToGpio(pin), ox64GpioToHeaderPin(gpio) | Convert between header and GPIO numbers; -1 if unavailable |
| ox64GpioToAdcChannel(gpio) | ADC channel, or -1 |
| analogRead(gpio), analogReadMillivolts(gpio) | Read 0–4095 or millivolts |
| ox64GpioToPwmChannel(gpio, bank) | PWM channel for bank 0 or 1 |
| ox64PwmSet(gpio, freq_hz, duty_percent) | Start bank 0 PWM; duty is 0–100 |
| ox64PwmSetBank(gpio, bank, freq_hz, duty_percent) | Start PWM on bank 0 or 1 |
| analogWrite(gpio, duty) | Bank 0 PWM at 1 kHz; duty is 0–255 |
| ox64PwmStop(gpio) | Stop PWM and make the pin an input |
| dacWrite(value), dacWriteMillivolts(mv), dacOff() | Control the DAC on header pin 29 (GPIO11) |

Existing functions such as pinMode(), digitalWrite(), digitalRead(),
attachInterrupt(), and ox64WaitForEdge() are unchanged.

### SSD1306 OLED in C

Include <ox64_ssd1306.h>. The functions are part of libox64pin, so
pkg-config --cflags --libs ox64-pin links them.

~~~c
#include <ox64_pin.h>
#include <ox64_ssd1306.h>

int main(void)
{
    ox64_ssd1306_t oled;

    pinMode(ox64HeaderPinToGpio(27), PIN_I2C2); /* header pin 27, SCL */
    pinMode(ox64HeaderPinToGpio(26), PIN_I2C2); /* header pin 26, SDA */
    ox64Ssd1306Init(&oled, 2, 0x3c, 128, 64);
    ox64Ssd1306Clear(&oled);
    ox64Ssd1306Text(&oled, "Hello Ox64!", 0, 0, 1, 1);
    ox64Ssd1306Show(&oled);
    ox64Ssd1306Close(&oled);
    ox64PinEnd();
    return 0;
}
~~~

| Function | Description |
|---|---|
| ox64Ssd1306Init(&oled, bus, addr, width, height) | Open /dev/i2c-<bus>. Width 64, 96 or 128; height 16, 32, 48 or 64 |
| ox64Ssd1306SetColumnOffset(&oled, offset) | Optional column offset, default 0 |
| ox64Ssd1306Fill(&oled, value) | Fill the buffer with 0 or 1 |
| ox64Ssd1306Clear(&oled) | Fill with 0 and show it |
| ox64Ssd1306Pixel(&oled, x, y, value) | Set one pixel |
| ox64Ssd1306Text(&oled, text, x, y, scale, color) | Draw 5x7 text; scale 1..16 |
| ox64Ssd1306Show(&oled) | Send the buffer in writes of at most 128 data bytes |
| ox64Ssd1306Power(&oled, on) | Turn the display on or off |
| ox64Ssd1306Close(&oled) | Close the I2C device |

See the [C API reference](pins-and-peripherals.md#libox64pin-c-api).

Build on the build machine:

~~~sh
OUT=/path/to/buildroot/output
export PATH=$OUT/host/bin:$PATH
export PKG_CONFIG_LIBDIR=$OUT/staging/usr/lib/pkgconfig
export PKG_CONFIG_SYSROOT_DIR=$OUT/staging
make -C package/ox64-pin/examples/c CC=$OUT/host/bin/riscv64-unknown-linux-gnu-gcc
~~~

Or compile one program:

~~~sh
$OUT/host/bin/riscv64-unknown-linux-gnu-gcc blink.c -o blink -lox64pin -pthread
~~~

Copy the resulting program to the Ox64. The shared library is installed in
/usr/lib/libox64pin.so; headers, the static library, and the pkg-config file
are in the Buildroot staging directory.

## Installed examples

| Example | Python | C | Wiring |
|---|---|---|---|
| Blink | blink.py | blink.c | LED and resistor on pin 12 (GPIO20) |
| Button interrupt | button_irq.py | button_irq.c | Button between pin 5 (GPIO13) and pin 28 (GND) |
| PWM fade | pwm_fade.py | pwm_fade.c | LED and resistor on pin 12 (GPIO20) |
| ADC read | adc_read.py | adc_read.c | Analog input on pin 34 (GPIO18) |
| DAC ramp | dac_ramp.py | dac_ramp.c | DAC output on pin 29 (GPIO11) |
| I2C scanner | i2c_scanner.py | i2c_scanner.c | Pin 27 (GPIO6, SCL), pin 26 (GPIO7, SDA) |
| OLED text | oled_hello.py | oled_hello.c | SSD1306 on pins 27, 26, 36 and 28 |
| SPI loopback | spi_loopback.py | spi_loopback.c | Wire between pin 21 (GPIO29) and pin 25 (GPIO30) |
| UART loopback | uart_loopback.py | uart_loopback.c | Wire between pin 4 (GPIO12) and pin 5 (GPIO13) |

Python examples are in /usr/share/ox64/examples/:

~~~sh
python3 /usr/share/ox64/examples/oled_hello.py
~~~

C sources and their Makefile are in /usr/share/ox64/examples/c/.

## Host tests

On a Linux build machine, run:

~~~sh
cd package/ox64-pin
python3 tests/run_tests.py
~~~

The tests simulate the GPIO hardware and sysfs; no board is required.
Use python3 tests/run_tests.py --c-only to run only the C tests.
