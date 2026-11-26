# Sideloadly Portable

A lightweight Windows launcher for running Sideloadly with portable user-data paths and automatic child-process cleanup.

## Features

- Keeps Sideloadly's roaming and local application data under the launcher directory.
- Sets `APPDATA`, `LOCALAPPDATA`, and the XDG config/cache/data environment variables before launch.
- Starts `Sideloadly.exe` suspended and assigns it to a Windows Job Object before resuming it.
- Uses `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` to terminate remaining job processes (including the daemon, when it remains in the job) after Sideloadly exits or the launcher closes.
- Does not modify the original `Sideloadly.exe` or `sideloadlydaemon.exe`.

## Requirements

- Windows x64
- Sideloadly for Windows
- MinGW-w64 with `g++` and `windres` (for building from source)

## Usage

1. Build or obtain `sideportable.exe`.
2. Place `sideportable.exe` in the same directory as `Sideloadly.exe`.
3. Run `sideportable.exe`.

The launcher creates these directories beside itself:

```text
.
├── sideportable.exe
├── Sideloadly.exe
├── profile/
│   ├── Roaming/
│   └── Local/
├── config/
├── cache/
├── data/
└── logs/
```

Sideloadly and its child processes inherit the portable environment variables. The launcher also uses its own directory as the working directory.

## Build

Run `build.bat` from a MinGW-w64 environment:

```bat
build.bat
```

The script compiles `Launcher.rc` with `windres`, then builds `src/Launcher.cpp` and links the resource into `sideportable.exe`.

You can also build manually:

```bat
windres Launcher.rc -O coff -o Launcher-res.o
g++ -std=c++17 -O2 -municode -mwindows -static -static-libgcc -static-libstdc++ ^
  src\Launcher.cpp Launcher-res.o -o sideportable.exe
```

## Configuration

`portable.ini` documents the intended portable directory layout and options. The current launcher implementation uses fixed directory names relative to the launcher and does not yet parse this INI file.

## Notes and limitations

- This project is currently Windows-only; it is not a macOS or Linux launcher.
- Portable redirection is based on inherited environment variables. Applications that obtain paths through other Windows APIs may still use their normal locations.
- Daemon cleanup depends on the daemon remaining in the launcher's Job Object. A process that explicitly breaks away or is otherwise not assigned to the job may outlive the launcher.
- Test with your Sideloadly version before relying on it. Keep backups of important Sideloadly data.

## License

GPL-3.0. See [LICENSE](LICENSE).
