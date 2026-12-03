# st - simple terminal
# See LICENSE file for copyright and license details.
.POSIX:

include config.mk

SRC = st.c x.c
OBJ = $(SRC:.c=.o)

all: st

config.h:
	cp config.def.h config.h

.c.o:
	$(CC) $(STCFLAGS) -c $<

st.o: config.h st.h win.h
x.o: arg.h boxdraw.h emoji.h config.h st.h win.h

$(OBJ): config.h config.mk

st: $(OBJ)
	$(CC) -o $@ $(OBJ) $(STLDFLAGS)

clean:
	rm -f st $(OBJ) st-$(VERSION).tar.gz tests/boxdraw_test tests/emoji_test

# Unit tests. boxdraw needs no X server; the emoji test needs one with RENDER
# (e.g. xvfb-run make test) and a colour emoji font, and skips itself without.
test: tests/boxdraw_test.c boxdraw.h tests/emoji_test.c emoji.h
	$(CC) -std=c99 -pedantic -Wall -Wextra -O2 $(STCPPFLAGS) -I. \
		-o tests/boxdraw_test tests/boxdraw_test.c -lm
	tests/boxdraw_test
	$(CC) -std=c99 -pedantic -Wall -Wextra -Wno-unused-function -O2 \
		$(STCPPFLAGS) $(INCS) -I. -o tests/emoji_test \
		tests/emoji_test.c $(LIBS)
	tests/emoji_test

dist: clean
	mkdir -p st-$(VERSION)
	cp -R FAQ LEGACY TODO LICENSE Makefile README.md config.mk\
		config.def.h st.info st.1 arg.h st.h win.h boxdraw.h emoji.h $(SRC)\
		st-$(VERSION)
	cp -R tests st-$(VERSION)
	tar -cf - st-$(VERSION) | gzip > st-$(VERSION).tar.gz
	rm -rf st-$(VERSION)

install: st
	mkdir -p $(DESTDIR)$(PREFIX)/bin
	cp -f st $(DESTDIR)$(PREFIX)/bin
	chmod 755 $(DESTDIR)$(PREFIX)/bin/st
	mkdir -p $(DESTDIR)$(MANPREFIX)/man1
	sed "s/VERSION/$(VERSION)/g" < st.1 > $(DESTDIR)$(MANPREFIX)/man1/st.1
	chmod 644 $(DESTDIR)$(MANPREFIX)/man1/st.1
	tic -sx st.info
	@echo Please see the README file regarding the terminfo entry of st.

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/st
	rm -f $(DESTDIR)$(MANPREFIX)/man1/st.1

.PHONY: all clean dist install uninstall test
