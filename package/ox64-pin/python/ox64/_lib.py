import ctypes
import errno
import math
import os

_lib = None

_I = ctypes.c_int
_U = ctypes.c_uint
_D = ctypes.c_double
CALLBACK = ctypes.CFUNCTYPE(None, _I, _I, ctypes.c_void_p)

_SIGNATURES = {
    "ox64PinBegin": [],
    "ox64PinEnd": [],
    "pinMode": [_I, _I],
    "digitalWrite": [_I, _I],
    "digitalRead": [_I],
    "ox64ReadInput": [_I],
    "ox64PinFunction": [_I, ctypes.POINTER(_I)],
    "attachInterrupt": [_I, CALLBACK, _I, ctypes.c_void_p],
    "detachInterrupt": [_I],
    "ox64WaitForEdge": [_I, _I, _I],
    "ox64HeaderPinToGpio": [_I],
    "ox64GpioToHeaderPin": [_I],
    "ox64GpioToAdcChannel": [_I],
    "analogRead": [_I],
    "analogReadMillivolts": [_I],
    "ox64GpioToPwmChannel": [_I, _I],
    "ox64PwmSet": [_I, _U, _D],
    "ox64PwmSetBank": [_I, _I, _U, _D],
    "analogWrite": [_I, _I],
    "ox64PwmStop": [_I],
    "dacWrite": [_I],
    "dacWriteMillivolts": [_I],
    "dacOff": [],
}

INPUT, OUTPUT, INPUT_PULLUP, INPUT_PULLDOWN = 0, 1, 2, 3
SPI0, I2C0, I2C1, ANALOG, DAC = 11, 15, 16, 20, 21
PWM0, PWM1, SPI1, I2C2, I2C3 = 26, 27, 28, 29, 30
UART0_RTS = 40
I2C_MODES = (I2C0, I2C1, I2C2, I2C3)
I2C_FUNCS = (5, 6, 19, 20)


def load():
    global _lib
    if _lib is None:
        path = os.environ.get("OX64_PIN_LIB", "libox64pin.so")
        lib = ctypes.CDLL(path, use_errno=True)
        for name, args in _SIGNATURES.items():
            fn = getattr(lib, name)
            fn.argtypes = args
            fn.restype = None if name == "ox64PinEnd" else _I
        _lib = lib
    return _lib


def call(name, *args):
    lib = load()
    ctypes.set_errno(0)
    result = getattr(lib, name)(*args)
    if result is not None and result < 0:
        err = ctypes.get_errno() or errno.EIO
        raise OSError(err, "%s: %s" % (name, os.strerror(err)))
    return result


def integer(value, name, low, high):
    if not isinstance(value, int):
        raise TypeError("%s must be an integer" % name)
    if not low <= value <= high:
        raise ValueError("%s must be between %d and %d" % (name, low, high))
    return int(value)


def number(value, name, low, high):
    if not isinstance(value, (int, float)):
        raise TypeError("%s must be a number" % name)
    if not math.isfinite(value) or not low <= value <= high:
        raise ValueError("%s must be between %s and %s" % (name, low, high))
    return value


def resolve(pin, gpio=None):
    if gpio is not None:
        if pin is not None:
            raise ValueError("specify either a header pin or gpio, not both")
        return integer(gpio, "gpio", 0, 43)
    if pin is None:
        raise ValueError("a 40-pin header pin number is required")
    pin = integer(pin, "header pin", 1, 40)
    result = load().ox64HeaderPinToGpio(pin)
    if result < 0:
        raise ValueError("header pin %d is not a GPIO" % pin)
    return result


def function(gpio):
    sig = _I(-1)
    func = call("ox64PinFunction", gpio, ctypes.byref(sig))
    return func, sig.value


def route(gpio, mode, func, uart_sig=None):
    current, sig = function(gpio)
    if current == func and (uart_sig is None or sig == uart_sig):
        return
    call("pinMode", gpio, mode)


def data_bytes(data):
    if isinstance(data, str):
        raise TypeError("expected bytes, not str; encode the string first")
    return bytes(data)


class Context:
    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, tb):
        if hasattr(self, "deinit"):
            self.deinit()
        else:
            self.close()
        return False
