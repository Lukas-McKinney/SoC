CC = gcc

COMMON_CFLAGS = -Wall -Wextra -Iinc -finput-charset=UTF-8 -fexec-charset=UTF-8
SRC = $(wildcard src/*.c)
GAME_SRC = $(filter-out src/console_game.c src/relay_server.c,$(SRC))
RULE_TEST_SRC = tests/rule_validation.c src/board_rules.c src/game_logic.c src/map.c src/debug_log.c
TRADE_TEST_SRC = tests/trade_validation.c $(filter-out src/soc.c,$(GAME_SRC))
REMOTE_PLAY_TEST_SRC = tests/remote_play_validation.c $(filter-out src/soc.c,$(GAME_SRC))
CONSOLE_SRC = src/console_game.c src/board_rules.c src/game_logic.c src/map.c src/debug_log.c
RELAY_SERVER_SRC = src/relay_server.c src/websocket.c

ifeq ($(OS),Windows_NT)
RAYLIB_INCLUDE ?= C:/raylib/w64devkit/x86_64-w64-mingw32/include
RAYLIB_LIB ?= C:/raylib/w64devkit/x86_64-w64-mingw32/lib

CFLAGS = $(COMMON_CFLAGS) -Wno-expansion-to-defined -isystem $(RAYLIB_INCLUDE) -pthread
GAME_LDFLAGS = -L$(RAYLIB_LIB) -lraylib -lopengl32 -lgdi32 -lwinmm -lws2_32 -lwinhttp -lbcrypt -pthread
RULE_TEST_LDFLAGS = $(GAME_LDFLAGS) -lm
RELAY_SERVER_CFLAGS = $(COMMON_CFLAGS) -Wno-expansion-to-defined -isystem $(RAYLIB_INCLUDE) -pthread
RELAY_SERVER_LDFLAGS = -lws2_32
TARGET = settlers.exe
RULE_TEST_TARGET = rules_test.exe
TRADE_TEST_TARGET = trade_test.exe
REMOTE_PLAY_TEST_TARGET = remote_play_test.exe
CONSOLE_TARGET = soc_console.exe
RELAY_SERVER_TARGET = soc_relay.exe
CLEAN_CMD = del /Q board_test.exe save_test.exe undo_test.exe layout_test.exe $(TARGET) $(RULE_TEST_TARGET) $(TRADE_TEST_TARGET) $(REMOTE_PLAY_TEST_TARGET) $(CONSOLE_TARGET) $(RELAY_SERVER_TARGET) 2>nul
ENSURE_RAYLIB = @:
else
PKG_CONFIG ?= pkg-config
RAYLIB_CFLAGS ?= $(shell $(PKG_CONFIG) --cflags raylib 2>/dev/null)
RAYLIB_LIBS ?= $(shell $(PKG_CONFIG) --libs raylib 2>/dev/null)
OPENSSL_CFLAGS ?= $(shell $(PKG_CONFIG) --cflags openssl 2>/dev/null)
OPENSSL_LIBS ?= $(shell $(PKG_CONFIG) --libs openssl 2>/dev/null)
RAYLIB_MISSING_MESSAGE = raylib was not found via pkg-config. Install raylib and pkg-config, or pass RAYLIB_CFLAGS/RAYLIB_LIBS to make
OPENSSL_MISSING_MESSAGE = OpenSSL was not found via pkg-config. Install OpenSSL and pkg-config, or pass OPENSSL_CFLAGS/OPENSSL_LIBS to make

CFLAGS = $(COMMON_CFLAGS) $(RAYLIB_CFLAGS) $(OPENSSL_CFLAGS) -pthread
GAME_LDFLAGS = $(RAYLIB_LIBS) $(OPENSSL_LIBS) -pthread
RULE_TEST_LDFLAGS = $(GAME_LDFLAGS) -lm
RELAY_SERVER_CFLAGS = $(COMMON_CFLAGS)
RELAY_SERVER_LDFLAGS =
TARGET = settlers
RULE_TEST_TARGET = rules_test
TRADE_TEST_TARGET = trade_test
REMOTE_PLAY_TEST_TARGET = remote_play_test
CONSOLE_TARGET = soc_console
RELAY_SERVER_TARGET = soc_relay
CLEAN_CMD = rm -f board_test save_test undo_test tls_test layout_test $(TARGET) $(RULE_TEST_TARGET) $(TRADE_TEST_TARGET) $(REMOTE_PLAY_TEST_TARGET) $(CONSOLE_TARGET) $(RELAY_SERVER_TARGET)

ifeq ($(strip $(RAYLIB_LIBS)),)
ENSURE_RAYLIB = @echo "$(RAYLIB_MISSING_MESSAGE)" >&2; exit 1
else ifeq ($(strip $(OPENSSL_LIBS)),)
ENSURE_RAYLIB = @echo "$(OPENSSL_MISSING_MESSAGE)" >&2; exit 1
else
ENSURE_RAYLIB = @:
endif
endif

all: $(TARGET)

rules-test: $(RULE_TEST_TARGET)

.PHONY: layout-test tls-test board-test save-test undo-test
undo-test:
	$(ENSURE_RAYLIB)
	$(CC) $(CFLAGS) tests/undo_validation.c $(filter-out src/soc.c,$(GAME_SRC)) $(RULE_TEST_LDFLAGS) -o undo_test
	./undo_test

save-test:
	$(ENSURE_RAYLIB)
	$(CC) $(CFLAGS) tests/save_validation.c $(filter-out src/soc.c,$(GAME_SRC)) $(RULE_TEST_LDFLAGS) -o save_test
	./save_test

board-test:
	$(CC) $(COMMON_CFLAGS) tests/board_validation.c src/map.c -o board_test
	./board_test

tls-test:
	$(CC) $(CFLAGS) tests/tls_validation.c src/netplay.c src/websocket.c $(OPENSSL_LIBS) -o tls_test
	python3 tests/tls_validation.py

layout-test:
	$(ENSURE_RAYLIB)
	$(CC) $(CFLAGS) tests/layout_validation.c $(filter-out src/soc.c,$(GAME_SRC)) $(RULE_TEST_LDFLAGS) -o layout_test
	./layout_test

trade-test: $(TRADE_TEST_TARGET)

remote-play-test: $(RELAY_SERVER_TARGET) $(REMOTE_PLAY_TEST_TARGET)
	./$(REMOTE_PLAY_TEST_TARGET)

console: $(CONSOLE_TARGET)

relay-server: $(RELAY_SERVER_TARGET)

package-windows: $(TARGET)
	powershell -ExecutionPolicy Bypass -File scripts/package_windows.ps1

.PHONY: package-linux
package-linux:
	bash scripts/package_linux.sh "$(VERSION)"

package-macos: $(TARGET)
	bash scripts/package_macos.sh

$(TARGET): $(GAME_SRC)
	$(ENSURE_RAYLIB)
	$(CC) $(CFLAGS) $(GAME_SRC) $(GAME_LDFLAGS) -o $(TARGET)

$(RULE_TEST_TARGET): $(RULE_TEST_SRC)
	$(ENSURE_RAYLIB)
	$(CC) $(CFLAGS) $(RULE_TEST_SRC) $(RULE_TEST_LDFLAGS) -o $(RULE_TEST_TARGET)

$(TRADE_TEST_TARGET): $(TRADE_TEST_SRC)
	$(ENSURE_RAYLIB)
	$(CC) $(CFLAGS) $(TRADE_TEST_SRC) $(RULE_TEST_LDFLAGS) -o $(TRADE_TEST_TARGET)

$(REMOTE_PLAY_TEST_TARGET): $(REMOTE_PLAY_TEST_SRC)
	$(ENSURE_RAYLIB)
	$(CC) $(CFLAGS) $(REMOTE_PLAY_TEST_SRC) $(RULE_TEST_LDFLAGS) -o $(REMOTE_PLAY_TEST_TARGET)

$(CONSOLE_TARGET): $(CONSOLE_SRC)
	$(ENSURE_RAYLIB)
	$(CC) $(CFLAGS) $(CONSOLE_SRC) $(RULE_TEST_LDFLAGS) -o $(CONSOLE_TARGET)

$(RELAY_SERVER_TARGET): $(RELAY_SERVER_SRC)
	$(CC) $(RELAY_SERVER_CFLAGS) $(RELAY_SERVER_SRC) $(RELAY_SERVER_LDFLAGS) -o $(RELAY_SERVER_TARGET)

clean:
	$(CLEAN_CMD)
