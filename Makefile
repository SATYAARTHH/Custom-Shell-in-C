CC     = gcc
CFLAGS = -Wall -Wextra -std=c99

TARGET = shell
SRC    = shell.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC)

clean:
	rm -f $(TARGET)
