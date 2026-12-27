CFLAGS ?= -O2
CFLAGS += -Wall -Wextra
LDLIBS += -pthread

all: ox64-pin libox64pin.a libox64pin.so

libox64pin.a: ox64_pin.o
	$(AR) rcs $@ $^

ox64-pin: ox64-pin.o libox64pin.a
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

libox64pin.so: ox64_pin_shared.o
	$(CC) $(LDFLAGS) -shared -Wl,-soname,libox64pin.so -o $@ $^ $(LDLIBS)

ox64_pin_shared.o: ox64_pin.c ox64_analog.inc ox64_pin.h table.inc
	$(CC) $(CFLAGS) -fPIC -c -o $@ ox64_pin.c

ox64_pin.o: ox64_pin.c ox64_analog.inc ox64_pin.h table.inc
ox64-pin.o: ox64-pin.c ox64_pin.h

clean:
	rm -f *.o *.a *.so ox64-pin

.PHONY: all clean
