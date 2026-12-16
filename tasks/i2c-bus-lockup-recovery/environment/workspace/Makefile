CC ?= gcc
CFLAGS := -std=c11 -Wall -Wextra -Werror -O2 -Iinclude -Isim

.PHONY: all smoke clean

all: smoke

smoke: build/smoke_test
	./build/smoke_test

build/smoke_test: src/sensor_driver.c sim/i2c_bus_sim.c tests/smoke_test.c
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $^

clean:
	rm -rf build
