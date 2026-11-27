# Steam Hour Idler (no login)

A lightweight Windows tool written in C that makes Steam count playtime for your games without actually running them. It uses the Steam client that is already open and logged in, so you never enter a username or password.

<img width="1101" height="637" alt="steam hour idler" src="https://github.com/user-attachments/assets/0434ff3a-eb3f-422f-bbe5-999902c5eaef" />


## How it works

For every App ID in `games.txt`, the program starts a tiny hidden helper process. That process loads the official Steamworks library (`steam_api64.dll`) and initialises it with the game's App ID, so Steam shows you as "playing" that game. Each helper uses about 3–5 MB of RAM and 0% CPU. While the idler runs, Windows won't go to sleep.

## Features

- No login needed: uses your running Steam client
- Idle up to 32 games at the same time
- Finds `steam_api64.dll` automatically in your installed Steam games
- Starts Steam if it isn't open, and restarts helpers if Steam closes
- Single small exe, no installer

## Usage

1. Download `SteamHourIdler.exe` from the [Releases](../../releases) page.
2. Make sure Steam is open and you're logged in.
3. Put the App IDs of your games in `games.txt`, one per line. The App ID is the number in the store link, for example `store.steampowered.com/app/730/` → `730`. You can also pass App IDs as arguments: `SteamHourIdler.exe 730 440`.
4. Double-click `SteamHourIdler.exe`.
5. To stop, close the window or press Ctrl+C.

**Good to know**

- You must own the game, otherwise it won't count.
- Hours count in real time, but all games count at once.
- Windows may show a SmartScreen warning because the exe isn't signed. Click "More info" → "Run anyway", or build it yourself from the source.
- Valve generally tolerates idlers, but use it at your own risk.

## Build from source

With MinGW-w64:

```
x86_64-w64-mingw32-gcc -O2 -s -o SteamHourIdler.exe src/idler.c -lshlwapi
```

## Built with

- C and the Windows API (processes, registry, file search)
- Steamworks API, loaded at runtime with `LoadLibrary` / `GetProcAddress`

## What I learned

- Working with the Windows API in C
- Loading a DLL at runtime and calling its functions
- Managing multiple child processes
- Reading Steam's library folders from its config files
