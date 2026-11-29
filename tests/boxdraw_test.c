/* See LICENSE file for copyright and license details. */
/*
 * Unit tests for boxdraw.h.  No X server or fonts needed.
 *
 *   tests/boxdraw_test              run all invariant checks
 *   tests/boxdraw_test show 2554 9 17   print one glyph as ASCII art
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../boxdraw.h"

#define MAXW 40
#define MAXH 64

static int bmp[MAXH][MAXW];
static int W, H, oob, overlap;

static void
fill(void *ctx, int x, int y, int w, int h)
{
	int i, j;

	(void)ctx;
	for (j = y; j < y + h; j++)
		for (i = x; i < x + w; i++) {
			if (i < 0 || j < 0 || i >= W || j >= H) {
				oob++;
				continue;
			}
			if (bmp[j][i])
				overlap++;
			bmp[j][i] = 1;
		}
}

static void
reset(int w, int h)
{
	W = w;
	H = h;
	oob = overlap = 0;
	memset(bmp, 0, sizeof(bmp));
}

static int
covered(void)
{
	int i, j, n = 0;

	for (j = 0; j < H; j++)
		for (i = 0; i < W; i++)
			n += bmp[j][i];
	return n;
}

static void
show(unsigned int u, int w, int h)
{
	int i, j;

	reset(w, h);
	boxdraw(u, w, h, fill, NULL);
	printf("U+%04X (%dx%d)\n", u, w, h);
	for (j = 0; j < h; j++) {
		for (i = 0; i < w; i++)
			putchar(bmp[j][i] ? '#' : '.');
		putchar('\n');
	}
}

static int bad;

#define CHECK(cond, ...) do { \
	if (!(cond)) { printf("FAIL: " __VA_ARGS__); putchar('\n'); bad++; } \
} while (0)

/* does any set pixel touch column x / row y? */
static int
touches_col(int x)
{
	int j, r = 0;

	for (j = 0; j < H; j++)
		r |= bmp[j][x];
	return r;
}

static int
touches_row(int y)
{
	int i, r = 0;

	for (i = 0; i < W; i++)
		r |= bmp[y][i];
	return r;
}

static void
draw(unsigned int u)
{
	boxdraw(u, W, H, fill, NULL);
}

int
main(int argc, char **argv)
{
	static const int sizes[][2] = {
		{6, 12}, {7, 14}, {8, 16}, {9, 17}, {10, 20}, {12, 24}, {14, 28}
	};
	static const unsigned int hlines[] = { 0x2500, 0x2501, 0x2550, 0x253c, 0x252c, 0x2534 };
	static const unsigned int vlines[] = { 0x2502, 0x2503, 0x2551, 0x253c, 0x251c, 0x2524 };
	unsigned int u;
	size_t s, k;

	if (argc >= 3 && !strcmp(argv[1], "show")) {
		show(strtoul(argv[2], NULL, 16),
		     argc > 3 ? atoi(argv[3]) : 9, argc > 4 ? atoi(argv[4]) : 17);
		return 0;
	}

	for (s = 0; s < sizeof(sizes) / sizeof(sizes[0]); s++) {
		int w = sizes[s][0], h = sizes[s][1];

		/* every codepoint: handled, in bounds, and visible */
		for (u = 0x2500; u <= 0x28ff; u++) {
			if (!boxdraw_isbox(u))
				continue;
			reset(w, h);
			CHECK(boxdraw(u, w, h, fill, NULL), "U+%04X unhandled", u);
			CHECK(!oob, "U+%04X draws outside the %dx%d cell", u, w, h);
			CHECK(u == 0x2800 || covered() > 0,
			      "U+%04X is empty at %dx%d", u, w, h);
		}

		/* characters that are not ours must be left to the font */
		reset(w, h);
		CHECK(!boxdraw('A', w, h, fill, NULL), "'A' must not be handled");
		CHECK(!boxdraw(0x25a0, w, h, fill, NULL), "U+25A0 must not be handled");

		/* complementary halves and quadrants tile the cell exactly */
		reset(w, h);
		draw(0x2580); draw(0x2584);
		CHECK(!overlap && covered() == w * h, "U+2580/2584 do not tile %dx%d", w, h);
		reset(w, h);
		draw(0x258c); draw(0x2590);
		CHECK(!overlap && covered() == w * h, "U+258C/2590 do not tile %dx%d", w, h);
		reset(w, h);
		draw(0x2598); draw(0x259d); draw(0x2596); draw(0x2597);
		CHECK(!overlap && covered() == w * h, "quadrants do not tile %dx%d", w, h);
		reset(w, h);
		draw(0x2588);
		CHECK(covered() == w * h, "full block incomplete at %dx%d", w, h);

		/* lines must reach the cell edges so neighbouring cells join */
		for (k = 0; k < sizeof(hlines) / sizeof(hlines[0]); k++) {
			reset(w, h);
			draw(hlines[k]);
			CHECK(touches_col(0) && touches_col(w - 1),
			      "U+%04X does not span the width at %dx%d", hlines[k], w, h);
		}
		for (k = 0; k < sizeof(vlines) / sizeof(vlines[0]); k++) {
			reset(w, h);
			draw(vlines[k]);
			CHECK(touches_row(0) && touches_row(h - 1),
			      "U+%04X does not span the height at %dx%d", vlines[k], w, h);
		}

		/* mirror symmetry of straight and crossing glyphs */
		{
			static const unsigned int sym[] = { 0x2500, 0x2502, 0x253c, 0x254b, 0x256c };
			int i, j, asym;

			for (k = 0; k < sizeof(sym) / sizeof(sym[0]); k++) {
				reset(w, h);
				draw(sym[k]);
				asym = 0;
				for (j = 0; j < h; j++)
					for (i = 0; i < w; i++)
						if (bmp[j][i] != bmp[j][w - 1 - i] && sym[k] != 0x2500)
							asym++;
				/* strokes centre within one pixel when the size is even/odd */
				CHECK(asym <= 2 * h, "U+%04X is lopsided at %dx%d", sym[k], w, h);
			}
		}
	}

	printf("%s (%d problem%s)\n", bad ? "FAIL" : "PASS", bad, bad == 1 ? "" : "s");
	return bad != 0;
}
