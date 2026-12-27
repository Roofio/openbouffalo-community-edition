"""Pin and peripheral programming for the Pine64 Ox64.

Pin numbers are the 40-pin header numbers. Use gpio=<number> for BL808 GPIO
numbers. Run programs as root.
"""
import atexit
import sys
import threading
import weakref

from . import _lib
from ._lib import Context, call, integer, number, resolve

_MISSING = object()
_active = weakref.WeakSet()
# The C interrupt thread can already have fetched a callback when it is
# detached. Keep detached trampolines alive until the process exits.
_retired_callbacks = []


def header_to_gpio(pin):
    """Return the BL808 GPIO number for a 40-pin header pin."""
    return resolve(pin)


def gpio_to_header(gpio):
    """Return the 40-pin header pin for a BL808 GPIO number."""
    gpio = integer(gpio, "gpio", 0, 43)
    pin = _lib.load().ox64GpioToHeaderPin(gpio)
    if pin < 0:
        raise ValueError("GPIO%d is not on the 40-pin header" % gpio)
    return pin


class _Device(Context):
    def _setup(self, pin, gpio):
        self.gpio = resolve(pin, gpio)
        header = _lib.load().ox64GpioToHeaderPin(self.gpio)
        self.pin = header if header >= 0 else None
        self._closed = False

    def _check(self):
        if self._closed:
            raise ValueError("object has been deinitialized")


class Pin(_Device):
    IN = 0
    OUT = 1
    PULL_NONE = 0
    PULL_UP = 1
    PULL_DOWN = 2
    IRQ_RISING = 1
    IRQ_FALLING = 2
    IRQ_BOTH = 3

    def __init__(self, pin=None, mode=IN, pull=None, *, gpio=None, value=None):
        self._setup(pin, gpio)
        if mode not in (self.IN, self.OUT):
            raise ValueError("mode must be Pin.IN or Pin.OUT")
        if pull not in (None, self.PULL_NONE, self.PULL_UP, self.PULL_DOWN):
            raise ValueError("invalid pull setting")
        if mode == self.OUT and pull not in (None, self.PULL_NONE):
            raise ValueError("pull settings apply only to input pins")
        if value is not None:
            integer(value, "value", 0, 1)
            if mode != self.OUT:
                raise ValueError("an initial value requires Pin.OUT")
        self.mode = mode
        self.pull = pull
        self._irq = None
        self._input_mode = {
            self.PULL_UP: _lib.INPUT_PULLUP,
            self.PULL_DOWN: _lib.INPUT_PULLDOWN,
        }.get(pull, _lib.INPUT)
        call("pinMode", self.gpio,
             _lib.OUTPUT if mode == self.OUT else self._input_mode)
        if value is not None:
            call("digitalWrite", self.gpio, int(value))
        _active.add(self)

    @classmethod
    def from_gpio(cls, gpio, mode=IN, pull=None, **kwargs):
        return cls(None, mode, pull, gpio=gpio, **kwargs)

    def value(self, v=_MISSING):
        self._check()
        if v is not _MISSING:
            if self.mode != self.OUT:
                raise ValueError("only output pins can be written")
            integer(v, "value", 0, 1)
            call("digitalWrite", self.gpio, int(v))
            return None
        return call("ox64ReadInput", self.gpio)

    def __call__(self, v=_MISSING):
        return self.value(v)

    def on(self):
        self.value(1)

    def off(self):
        self.value(0)

    def toggle(self):
        self.value(0 if self.value() else 1)

    def _edge(self, edge):
        if edge not in (self.IRQ_RISING, self.IRQ_FALLING, self.IRQ_BOTH):
            raise ValueError("invalid edge")
        if self.mode != self.IN:
            raise ValueError("edge detection requires an input pin")

    def wait(self, edge=IRQ_RISING, timeout_ms=-1):
        """Wait for an edge. Return IRQ_RISING or IRQ_FALLING, or 0 on timeout."""
        self._check()
        self._edge(edge)
        timeout_ms = integer(timeout_ms, "timeout_ms", -1, 2147483647)
        if self._irq is not None:
            raise OSError(16, "pin has an attached interrupt")
        try:
            return call("ox64WaitForEdge", self.gpio, edge, timeout_ms)
        finally:
            call("pinMode", self.gpio, self._input_mode)

    def irq(self, handler, trigger=IRQ_RISING):
        """Call handler(pin) from a background thread on each edge.

        Pass None to remove the interrupt.
        """
        self._check()
        if handler is None:
            self._detach()
            return
        self._edge(trigger)
        if not callable(handler):
            raise TypeError("handler must be callable or None")
        self._detach()

        state = {"active": True, "running": 0}
        cond = threading.Condition()
        state["cond"] = cond

        def dispatch(gpio, edge, arg):
            with cond:
                if not state["active"]:
                    return
                state["running"] += 1
            stack = getattr(_local, "states", ())
            _local.states = stack + (state,)
            try:
                handler(self)
            except BaseException:
                sys.excepthook(*sys.exc_info())
            finally:
                _local.states = stack
                with cond:
                    state["running"] -= 1
                    cond.notify_all()

        callback = _lib.CALLBACK(dispatch)
        state["callback"] = callback
        call("attachInterrupt", self.gpio, callback, trigger, None)
        self._irq = state

    def _detach(self):
        state = self._irq
        if state is None:
            return
        cond = state["cond"]
        with cond:
            state["active"] = False
        call("detachInterrupt", self.gpio)
        self._irq = None
        _retired_callbacks.append(state["callback"])
        # A handler may disable its own interrupt.
        if not _in_callback(state):
            with cond:
                while state["running"]:
                    cond.wait()
        call("pinMode", self.gpio, self._input_mode)

    def deinit(self):
        if self._closed:
            return
        try:
            self._detach()
        finally:
            self._closed = True
            _active.discard(self)
        if self.mode == self.OUT:
            call("digitalWrite", self.gpio, 0)
        call("pinMode", self.gpio, _lib.INPUT)

    close = deinit


_local = threading.local()


def _in_callback(state):
    return state in getattr(_local, "states", ())


class PWM(_Device):
    def __init__(self, pin=None, freq=1000, duty=0.0, *, bank=0, gpio=None):
        self._setup(pin, gpio)
        self.bank = integer(bank, "bank", 0, 1)
        self._freq = integer(freq, "freq", 1, 40000000)
        self._duty = float(number(duty, "duty", 0, 100))
        self.channel = call("ox64GpioToPwmChannel", self.gpio, self.bank)
        self._apply(self._freq, self._duty)
        _active.add(self)

    @classmethod
    def from_gpio(cls, gpio, freq=1000, duty=0.0, *, bank=0):
        return cls(None, freq, duty, bank=bank, gpio=gpio)

    def _apply(self, freq, duty):
        self._check()
        call("ox64PwmSetBank", self.gpio, self.bank, freq, float(duty))
        self._freq = freq
        self._duty = float(duty)

    def freq(self, hz=_MISSING):
        self._check()
        if hz is _MISSING:
            return self._freq
        self._apply(integer(hz, "freq", 1, 40000000), self._duty)

    def duty(self, percent=_MISSING):
        self._check()
        if percent is _MISSING:
            return self._duty
        self._apply(self._freq, number(percent, "duty", 0, 100))

    def duty_u16(self, val=_MISSING):
        self._check()
        if val is _MISSING:
            return int(round(self._duty * 65535 / 100.0))
        self.duty(integer(val, "duty_u16", 0, 65535) * 100.0 / 65535)

    def deinit(self):
        if self._closed:
            return
        self._closed = True
        _active.discard(self)
        func, _ = _lib.function(self.gpio)
        if func == 16 + self.bank:
            call("ox64PwmStop", self.gpio)

    close = deinit


class ADC(_Device):
    def __init__(self, pin=None, *, gpio=None):
        self._setup(pin, gpio)
        self.channel = call("ox64GpioToAdcChannel", self.gpio)

    @classmethod
    def from_gpio(cls, gpio):
        return cls(None, gpio=gpio)

    def read_raw(self):
        self._check()
        return call("analogRead", self.gpio)

    def read_u16(self):
        return self.read_raw() * 65535 // 4095

    def read_mv(self):
        self._check()
        return call("analogReadMillivolts", self.gpio)

    def read_volts(self):
        return self.read_mv() / 1000.0

    def deinit(self):
        self._closed = True

    close = deinit


class DAC(_Device):
    def __init__(self, pin=_MISSING, *, gpio=None):
        if pin is _MISSING:
            pin = 29 if gpio is None else None
        self._setup(pin, gpio)
        if self.gpio != 11:
            raise ValueError("the DAC is only available on header pin 29 (GPIO11)")
        _active.add(self)

    @classmethod
    def from_gpio(cls, gpio=11):
        return cls(None, gpio=gpio)

    def write_raw(self, val):
        self._check()
        call("dacWrite", integer(val, "DAC value", 0, 1023))

    def write_mv(self, mv):
        self._check()
        mv = number(mv, "millivolts", 200, 1800)
        if isinstance(mv, int):
            call("dacWriteMillivolts", mv)
        else:
            call("dacWrite", int(round((mv - 200) * 1023 / 1600.0)))

    def write_volts(self, v):
        self.write_mv(number(v, "volts", 0.2, 1.8) * 1000.0)

    def off(self):
        self._check()
        call("dacOff")

    def deinit(self):
        if self._closed:
            return
        self._closed = True
        _active.discard(self)
        call("dacOff")

    close = deinit


@atexit.register
def _cleanup():
    for device in list(_active):
        try:
            if isinstance(device, Pin):
                if device._irq is not None:
                    device._detach()
            elif isinstance(device, PWM):
                device.deinit()
            elif isinstance(device, DAC):
                device.deinit()
        except Exception:
            pass


from .buses import I2C, SPI, UART

__all__ = ["Pin", "PWM", "ADC", "DAC", "I2C", "SPI", "UART",
           "header_to_gpio", "gpio_to_header"]
