CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -Iinclude
SRC = src/calendar.c src/solar.c src/pillars.c src/tables.c src/score.c src/main.c
BIN = bazi_cli

$(BIN): $(SRC)
	$(CC) $(CFLAGS) -o $(BIN) $(SRC) -lm

clean:
	rm -f $(BIN)

.PHONY: clean
