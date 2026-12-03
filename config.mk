# st version
VERSION = 0.9.3

# Customize below to fit your system

# paths
PREFIX = /usr/local
MANPREFIX = $(PREFIX)/share/man

PKG_CONFIG = pkg-config

# includes and libs
INCS = `$(PKG_CONFIG) --cflags x11 xft xrender fontconfig freetype2`
LIBS = -lm -lrt -lutil `$(PKG_CONFIG) --libs x11 xft xrender fontconfig freetype2`

# flags
# NOTE: The backslashes before the quotes are strictly required!
STCPPFLAGS = -DVERSION=\"$(VERSION)\" -D_XOPEN_SOURCE=600
STCFLAGS = -std=c99 -pedantic -Wall -Wno-deprecated-declarations -O2 -flto \
	-fstack-protector-strong $(INCS) $(STCPPFLAGS) $(CPPFLAGS) $(CFLAGS)
STLDFLAGS = -s -flto -Wl,-z,relro -Wl,-z,now $(LIBS) $(LDFLAGS)

# compiler and linker
CC = cc
