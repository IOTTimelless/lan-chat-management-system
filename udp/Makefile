CC = gcc
CFLAGS = -Wall -Wextra
TARGET = udp_chat
SRC = udp_chat.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC) -lpthread

clean:
	rm -f $(TARGET) *.o chat.log

.PHONY: all clean
