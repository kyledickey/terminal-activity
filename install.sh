#!/bin/sh
set -eu

platform=$(uname -s)
case "$platform" in
  Darwin)
    if ! command -v xcrun >/dev/null 2>&1 || ! xcrun --find clang++ >/dev/null 2>&1; then
      printf '%s\n' 'Install the Xcode Command Line Tools first: xcode-select --install' >&2
      exit 1
    fi
    ;;
  Linux)
    if ! command -v cmake >/dev/null 2>&1 || ! pkg-config --exists pangocairo zlib; then
      printf '%s\n' 'Install CMake, pkg-config, a C++20 compiler, Pango/Cairo and zlib development files.' >&2
      exit 1
    fi
    ;;
  *) printf '%s\n' 'terminal-activity supports macOS and Linux.' >&2; exit 1 ;;
esac
if ! command -v curl >/dev/null 2>&1; then
  printf '%s\n' 'curl is required to download terminal-activity.' >&2
  exit 1
fi

source_url=${TERMINAL_ACTIVITY_SOURCE_URL:-https://github.com/kyledickey/terminal-activity/archive/refs/heads/linux-support.tar.gz}
install_dir=${TERMINAL_ACTIVITY_INSTALL_DIR:-"$HOME/.local/bin"}
tmp_dir=$(mktemp -d "${TMPDIR:-/tmp}/terminal-activity.XXXXXXXX")
trap 'rm -rf "$tmp_dir"' EXIT HUP INT TERM
printf '%s\n' 'Downloading terminal-activity…'
curl -fsSL "$source_url" -o "$tmp_dir/source.tar.gz"
mkdir "$tmp_dir/source"
tar -xzf "$tmp_dir/source.tar.gz" -C "$tmp_dir/source" --strip-components 1
printf '%s\n' 'Building terminal-activity (this may take a minute)…'
if [ "$platform" = Linux ]; then
  cmake -S "$tmp_dir/source" -B "$tmp_dir/build" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
  cmake --build "$tmp_dir/build" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-4}"
  binary="$tmp_dir/build/terminal-activity"
else
  xcrun clang++ -std=c++20 -O2 -DNDEBUG -I"$tmp_dir/source/vendor" -I"$tmp_dir/source/src" \
    "$tmp_dir"/source/vendor/axtui/*.cpp "$tmp_dir"/source/src/*.cpp \
    -framework CoreText -framework ImageIO -framework CoreGraphics -framework CoreFoundation -lz \
    -o "$tmp_dir/terminal-activity"
  binary="$tmp_dir/terminal-activity"
fi
mkdir -p "$install_dir"
install -m 755 "$binary" "$install_dir/terminal-activity"
printf '\nInstalled %s/terminal-activity\n' "$install_dir"
case ":$PATH:" in
  *":$install_dir:"*) ;;
  *) printf 'Add %s to your PATH, then run terminal-activity.\n' "$install_dir" ;;
esac
