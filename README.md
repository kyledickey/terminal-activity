<div align="center">

# Terminal Activity
### A live, chip-inspired activity monitor for macOS and Linux terminals. Explore CPU cores, memory, network, CPU cycles and processes, or switch to an animated wall that responds to your system.

[![CI](https://github.com/govijr/fix-storage/actions/workflows/ci.yml/badge.svg)](https://github.com/govijr/fix-storage/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/govijr/fix-storage?color=4ade80)](https://github.com/govijr/fix-storage/releases)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
![macOS | Linux](https://img.shields.io/badge/platform-macOS%20%7C%20Linux-lightgrey)


<img width="3344" height="2160" alt="image" src="https://github.com/user-attachments/assets/9df7a44c-5059-465a-ac94-e9a9f46a0178" />

</div>

## Install

Linux requires a C++20 compiler, CMake, pkg-config, Pango/Cairo and zlib. On CachyOS or Arch, install them with `sudo pacman -S --needed base-devel cmake pango cairo zlib`.

macOS requires the Xcode Command Line Tools.

### Homebrew (macOS)

```sh
brew tap govijr/tap
brew install govijr/tap/terminal-activity
```

The formula builds terminal-activity from source. To update it later, run `brew update` followed by `brew upgrade terminal-activity`.

### Install script

The installer downloads the source, builds for your system, and installs `terminal-activity` in `~/.local/bin`:

```sh
curl -fsSL https://raw.githubusercontent.com/kyledickey/terminal-activity/linux-support/install.sh | sh
```

If the command isn't found after installation, add `~/.local/bin` to your shell's `PATH`. To install elsewhere, download the script and set `TERMINAL_ACTIVITY_INSTALL_DIR` before running it.

## Run

```sh
terminal-activity
terminal-activity --dump
terminal-activity --no-network
terminal-activity --shot activity.png --size 120x40
terminal-activity --view wall
terminal-activity --help
```

CPU and GPU temperatures are averaged from readable hardware sensors and shown in Celsius. Sensors vary by machine; `—` means no supported reading is available. On macOS, temperature data uses an undocumented, read-only AppleSMC interface, which may change in future macOS versions.

Linux reads procfs and hwmon without root. CPU sensors use k10temp, zenpower or coretemp. AMD graphics use amdgpu and NVIDIA graphics use `nvidia-smi` when installed. Both appear on hybrid systems. Used memory is total minus available. Process memory is RSS and disk rates sum readable process I/O counters. Network totals include all up interfaces except loopback, so bridges and virtual interfaces may count the same traffic twice.

Linux shows paging in place of hardware cycles and IPC. Per-process network rates and connection lists are unavailable. The `--no-network` option leaves interface totals enabled on both platforms.

The live interface requires a terminal with the Kitty graphics protocol, such as Rex, Ghostty, Kitty or WezTerm. It reads local system information and does not need root. `--dump` and `--shot` don't require a graphics-capable terminal.

Click a card or press **1–4** to inspect it. Use **←/→** to change CPU core, **Enter** on a process for details, **/** to filter, **e** for activity events, and **s** to change sort. **w** switches to the animated wall; **f** changes its focus and **l** toggles the legend. Space pauses and **q** quits.

Colors follow terminal-reported theme colors and refresh while running. Some terminals, including Rex 1.0.2, don't report their exact background and foreground; in those cases the monitor approximates them using ANSI palette colors 0 and 7. The event history and process charts last only for the current run.

## Build from source

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/terminal-activity
```

Built with **AXTUI**, a new C++ TUI package launching soon. The renderer is included in this repository, so terminal-activity builds independently.
