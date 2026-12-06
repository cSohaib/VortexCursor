CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra -Werror -std=c11 -D_POSIX_C_SOURCE=200809L -Iinclude
LDFLAGS ?= -lm

PREFIX     ?= /usr/local
BINDIR     ?= $(PREFIX)/bin
SYSCONFDIR ?= /etc/vortexcursor
SYSTEMDDIR ?= /etc/systemd/system

CORE_SRCS = \
	src/cursor_state.c \
	src/keynames.c \
	src/shortcut.c \
	src/config.c

LINUX_SRCS = \
	src/display_detect.c \
	src/uinput_output.c \
	src/evdev_input.c \
	src/main.c

TARGET      = build/vortexcursor
TEST_TARGET = build/test_vortex

.PHONY: all clean test install uninstall

all: $(TARGET)

build:
	mkdir -p build

$(TARGET): $(CORE_SRCS) $(LINUX_SRCS) | build
	$(CC) $(CFLAGS) $(CORE_SRCS) $(LINUX_SRCS) -o $(TARGET) $(LDFLAGS)

$(TEST_TARGET): $(CORE_SRCS) tests/test_vortex.c | build
	$(CC) $(CFLAGS) $(CORE_SRCS) tests/test_vortex.c -o $(TEST_TARGET) $(LDFLAGS)

test: $(TEST_TARGET)
	./$(TEST_TARGET)

install: $(TARGET)
	install -d $(DESTDIR)$(BINDIR)
	install -m 0755 $(TARGET) $(DESTDIR)$(BINDIR)/vortexcursor
	install -d $(DESTDIR)$(SYSCONFDIR)
	@if [ ! -f "$(DESTDIR)$(SYSCONFDIR)/vortexcursor.conf" ]; then \
		install -m 0644 config/vortexcursor.conf $(DESTDIR)$(SYSCONFDIR)/vortexcursor.conf; \
		echo "Installed default config to $(DESTDIR)$(SYSCONFDIR)/vortexcursor.conf"; \
	else \
		echo "Preserving existing $(DESTDIR)$(SYSCONFDIR)/vortexcursor.conf"; \
	fi
	install -d $(DESTDIR)$(SYSTEMDDIR)
	install -m 0644 systemd/vortexcursor.service $(DESTDIR)$(SYSTEMDDIR)/vortexcursor.service
	@echo "Installed systemd service to $(DESTDIR)$(SYSTEMDDIR)/vortexcursor.service"

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/vortexcursor
	rm -f $(DESTDIR)$(SYSTEMDDIR)/vortexcursor.service
	@echo "Removed binary and systemd unit. Config in $(DESTDIR)$(SYSCONFDIR) was preserved."

clean:
	rm -rf build
