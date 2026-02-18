CC = gcc
CFLAGS = -Wall -O2 -static
LIBS = -lncurses -ltinfo -lX11 -lxcb -lXau -lXdmcp -lXtst -lXext -lm -ldl -lpthread

TARGET = rcxkbm
SRC = rcxkbm.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC) $(LIBS)

clean:
	rm -f $(TARGET)

install: $(TARGET)
	install -m 755 $(TARGET) /usr/local/bin/

.PHONY: all clean install
