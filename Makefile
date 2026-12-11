CC       = gcc
CFLAGS   = -Wall -Wextra -Iinclude
LDFLAGS  = -lsqlite3
SRC      = src/main.c src/data.c src/grid.c src/db.c src/security.c src/dsa.c src/server.c
TEST_SRC = src/test_suite.c src/data.c src/grid.c src/db.c src/security.c src/dsa.c
TARGET   = timetable
TEST_BIN = test_runner
WEB_DIR  = web
WEB_PORT = 8080

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC) $(LDFLAGS)

$(TEST_BIN): $(TEST_SRC)
	$(CC) $(CFLAGS) -o $(TEST_BIN) $(TEST_SRC) $(LDFLAGS)

test: $(TEST_BIN)
	./$(TEST_BIN)

run: $(TARGET)
	./$(TARGET)

web: $(TARGET)
	@echo "Starting pure C UniPlan Web Application Server on port $(WEB_PORT)..."
	./$(TARGET) --server $(WEB_PORT)

clean:
	rm -f $(TARGET) $(TEST_BIN) timetable.db timetable.db-wal timetable.db-shm timetable.txt test_timetable.db test_export.txt

.PHONY: run web test clean
