# The headers of the app interface come from FOS TV: https://github.com/ferdisahin/fos-tv
SDK ?= ../fos-tv/sdk
CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -Werror
VERSION := $(shell sed -n 's/.*"version": *"\([^"]*\)".*/\1/p' app.json)
FLAGS = -std=gnu11 -I$(SDK) -DAPP_VERSION='"$(VERSION)"' $(shell pkg-config --cflags gio-2.0)

app: app.c app.json $(wildcard $(SDK)/*.h) $(EXTRA)
	$(CC) $(CFLAGS) $(FLAGS) $(DEFINES) -o $@ app.c $(shell pkg-config --libs gio-2.0)

test: app.c
	$(CC) $(CFLAGS) $(FLAGS) $(DEFINES) -DFOS_APP_NO_MAIN -o test-app test.c $(shell pkg-config --libs gio-2.0) && ./test-app; status=$$?; rm -f test-app; exit $$status

clean:
	rm -f app test-app

.PHONY: test clean
