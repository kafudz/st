st - simple terminal
--------------------
st is a simple terminal emulator for X which sucks less.


Requirements
------------
In order to build st you need the Xlib header files.


Installation
------------
Edit config.mk to match your local setup (st is installed into
the /usr/local namespace by default).

Afterwards enter the following command to build and install st (if
necessary as root):

    make clean install


Running st
----------
If you did not install st with make clean install, you must compile
the st terminfo entry with the following command:

    tic -sx st.info

See the man page for additional details.

Credits
-------
Based on Aurélien APTEL <aurelien dot aptel at gmail dot com> bt source code.

My personal fork of [st](https://st.suckless.org/), the simple terminal for X11.

Based on the suckless `st` and kept for **my own use**.  
Everything not listed below is upstream code; the notes here are mine.

## Personal use

This repo is for **my own setup**.  
It is not a general-purpose project, and I don’t guarantee it will work on your machine.  
Feel free to read/copy it, but expect to edit the source (especially `config.h`) for your own system.

## What’s different

- Personal fork of upstream st.
- `config.h` may be tweaked for my setup (fonts, colors, patches).
- Dragging a selection past the top or bottom edge auto-scrolls the scrollback, so text outside the visible screen can be selected and copied.
- **Pixel-exact box drawing** (`boxdraw.h`): box drawing (`U+2500-257F`: light,
  heavy, double, dashed, rounded corners, diagonals), block elements
  (`U+2580-259F`) and braille (`U+2800-28FF`) are drawn as integer rectangles
  aligned to the cell grid instead of using font outlines. Lines meet exactly
  at cell edges (no seams or blur) at every font size, which is what makes TUI
  borders, `htop`/`btop` graphs, `tree` output and braille plots look sharp.
- **Full-colour emoji** (`emoji.h`): emoji are rendered in colour from a colour
  font (default `Noto Color Emoji`, set `emojifont` in `config.h`, `NULL` to
  disable), scaled to the cell with a box filter and composited with XRender,
  so they are sharp at any font size and never go through Xft, which cannot
  draw them. Zero-width joiners and variation selectors no longer leave stray
  cells behind. Needs `libxrender` to build.
- **Crisper text**: no forced FreeType auto-hinter, light hinting, an ordered
  font fallback chain with Nerd Font symbols (see the comment above `font` in
  `config.h` for subpixel / hintfull options).
- **Midnight Slate palette** on a `#121314` background instead of raw X11 color
  names (`blue2` is `#0000ee`, which is unreadable on dark backgrounds). Every
  color is contrast-checked against the backdrop: accents clear 6.7:1, dim
  gray clears 5:1, foreground is 13.5:1, and the cursor uses dark glyph text.
  Also includes a bar cursor and word delimiters that stop at quotes and
  brackets on double-click.
- `Build_Install.sh` works on apt, dnf, pacman, zypper and apk, only installs
  packages that are missing, uses `sudo` only when the target needs it
  (`PREFIX=$HOME/.local ./Build_Install.sh` needs none), and runs the tests.
- `make test` runs the box drawing unit tests (no X server needed);
  `tests/boxdraw_test show 2554 9 17` prints any glyph as ASCII art.
- Hardened build flags: `-fstack-protector-strong`, `-z relro -z now`.
- See the [commit history](https://github.com/kafudz/st/commits/master) for exact changes 
