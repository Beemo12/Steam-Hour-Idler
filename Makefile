# Build SteamHourIdler.exe
#   Windows (MinGW-w64 / MSYS2):  mingw32-make   (or: make)
#   Linux (cross-compile):        make
ifeq ($(OS),Windows_NT)
  CC = gcc
else
  CC = x86_64-w64-mingw32-gcc
endif

CFLAGS = -O2 -Wall -Wextra
LDLIBS = -lshlwapi
SRC    = src/main.c src/child.c src/steam.c src/games.c src/util.c

SteamHourIdler.exe: $(SRC) src/idler.h
	$(CC) $(CFLAGS) -s -o $@ $(SRC) $(LDLIBS)

clean:
	rm -f SteamHourIdler.exe

.PHONY: clean
