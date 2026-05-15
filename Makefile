CC = gcc
CFLAGS = -Wall -Wextra

all:
	$(MAKE) -C tcp
	$(MAKE) -C udp

clean:
	$(MAKE) -C tcp clean
	$(MAKE) -C udp clean

.PHONY: all clean
