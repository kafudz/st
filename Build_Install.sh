#!/usr/bin/env bash
# Build and install this st fork.  Safe to re-run.
#
#   ./Build_Install.sh                  # install to /usr/local
#   PREFIX=$HOME/.local ./Build_Install.sh   # per-user install, no sudo needed
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"

PREFIX="${PREFIX:-/usr/local}"

say()  { printf '\033[1;34m==>\033[0m %s\n' "$*"; }
warn() { printf '\033[1;33mwarning:\033[0m %s\n' "$*" >&2; }
die()  { printf '\033[1;31merror:\033[0m %s\n' "$*" >&2; exit 1; }

# Use sudo only when we are not root.
as_root() {
	if [ "$(id -u)" -eq 0 ]; then "$@"; else sudo "$@"; fi
}

# Can the PREFIX be written without elevated rights?
needs_root_for_install() {
	local probe="$PREFIX"
	while [ ! -e "$probe" ]; do probe="$(dirname "$probe")"; done
	[ ! -w "$probe" ]
}

deps_present() {
	command -v cc >/dev/null 2>&1 &&
	command -v make >/dev/null 2>&1 &&
	command -v tic >/dev/null 2>&1 &&
	command -v pkg-config >/dev/null 2>&1 &&
	pkg-config --exists x11 xft xrender fontconfig freetype2
}

install_deps() {
	if command -v apt-get >/dev/null 2>&1; then
		# The FreeType dev package was renamed in newer Debian/Ubuntu.
		local ft=libfreetype6-dev
		apt-cache show libfreetype-dev >/dev/null 2>&1 && ft=libfreetype-dev
		as_root apt-get update
		as_root apt-get install -y build-essential pkg-config ncurses-bin \
			libx11-dev libxft-dev libxrender-dev libfontconfig1-dev "$ft"
	elif command -v dnf >/dev/null 2>&1; then
		as_root dnf install -y gcc make pkgconf-pkg-config ncurses \
			libX11-devel libXft-devel libXrender-devel fontconfig-devel freetype-devel
	elif command -v pacman >/dev/null 2>&1; then
		as_root pacman -S --needed --noconfirm base-devel pkgconf ncurses \
			libx11 libxft libxrender fontconfig freetype2
	elif command -v zypper >/dev/null 2>&1; then
		as_root zypper --non-interactive install gcc make pkg-config ncurses-utils \
			libX11-devel libXft-devel libXrender-devel fontconfig-devel freetype2-devel
	elif command -v apk >/dev/null 2>&1; then
		as_root apk add build-base pkgconf ncurses \
			libx11-dev libxft-dev libxrender-dev fontconfig-dev freetype-dev
	else
		die "unknown package manager; install a C compiler, make, pkg-config, ncurses (tic)
       and the development files for x11, xft, xrender, fontconfig and freetype2, then re-run."
	fi
}

if deps_present; then
	say "Build dependencies already present."
else
	say "Installing build dependencies..."
	install_deps
	deps_present || die "dependencies are still missing after installation."
fi

say "Running unit tests (box drawing; emoji if an X server is available)..."
make test

say "Cleaning previous build..."
make clean

say "Building st (optimized, LTO)..."
make -j"$(nproc 2>/dev/null || echo 2)"

say "Installing st to $PREFIX ..."
if needs_root_for_install; then
	as_root make PREFIX="$PREFIX" install
else
	make PREFIX="$PREFIX" install
fi

# st silently falls back to a default font if none of the configured ones exist.
if command -v fc-list >/dev/null 2>&1 && ! fc-list | grep -qi 'Nerd Font'; then
	warn "no Nerd Font found; icons and powerline glyphs will be missing."
	warn "install e.g. VictorMono Nerd Font or JetBrainsMono Nerd Font (see config.h)."
fi

if command -v fc-list >/dev/null 2>&1 && [ -z "$(fc-list ':color=true' family 2>/dev/null)" ]; then
	warn "no colour emoji font found; emoji will use the regular fonts."
	warn "install one, e.g. Noto Color Emoji (fonts-noto-color-emoji / noto-fonts-emoji)."
fi

say "Done. Run: st"
