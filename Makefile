CC = gcc
CFLAGS = -O2 -Wall -Wextra -std=c11

OBJS = memoria.o simulador.o comparador.o main.o
TARGET = simulador

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
