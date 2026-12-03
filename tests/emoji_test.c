/* See LICENSE file for copyright and license details. */
/*
 * Tests for emoji.h.  Needs an X server with the RENDER extension (e.g.
 * xvfb-run make test) and a colour emoji font; skips (exit 0) without them.
 * Set EMOJI_TEST_PPM=file.ppm to also dump a sample strip for inspection.
 */
#include <stdio.h>

#include "../emoji.h"

static int failed, checks;

#define CHECK(cond, ...) do { \
	checks++; \
	if (!(cond)) { \
		failed++; \
		fprintf(stderr, "FAIL line %d: ", __LINE__); \
		fprintf(stderr, __VA_ARGS__); \
		fputc('\n', stderr); \
	} \
} while (0)

#define A(p) (((p) >> 24) & 0xff)
#define R(p) (((p) >> 16) & 0xff)
#define G(p) (((p) >> 8) & 0xff)
#define B(p) ((p) & 0xff)

static unsigned long
pix(XImage *im, int x, int y)
{
	return XGetPixel(im, x, y);
}

int
main(void)
{
	Display *dpy;
	int scr, ow, oh, x, y, i;
	uint32_t *buf, p;
	Window win;
	Pixmap pm;
	GC gc;
	Picture dst;
	XImage *im;
	unsigned long bg = 0x203040;
	const uint32_t strip[] = { 0x1F600, 0x1F525, 0x2764, 0x1F44D, 0x1F680,
	                           0x1F389, 0x1F422, 0x2705 };
	const char *ppm;

	CHECK(!emoji_candidate('A'), "ASCII is not a candidate");
	CHECK(!emoji_candidate(0x4E2D), "CJK ideograph is not a candidate");
	CHECK(emoji_candidate(0x1F600), "U+1F600 is a candidate");
	CHECK(emoji_candidate(0x2764), "U+2764 is a candidate");
	CHECK(!emoji_has(0x1F600), "nothing loaded before emoji_init");

	if (!(dpy = XOpenDisplay(NULL))) {
		puts("emoji_test: no X display, skipping font/draw tests");
		return failed ? 1 : 0;
	}
	scr = DefaultScreen(dpy);

	if (emoji_init(dpy, "Noto Color Emoji") < 0) {
		puts("emoji_test: no colour emoji font or no RENDER, skipping");
		return failed ? 1 : 0;
	}
	CHECK(emoji_init(dpy, "Noto Color Emoji") == 0, "init is idempotent");
	CHECK(emoji_has(0x1F600), "font has U+1F600");
	CHECK(!emoji_has(0x4E2D), "font lacks CJK");

	/* wide cell: width limited, round face is opaque in the middle only */
	CHECK(emoji_render(0x1F600, 18, 20, &buf, &ow, &oh) == 0, "render 18x20");
	CHECK(ow == 18, "fits wide cell width, got %d", ow);
	CHECK(oh >= 15 && oh <= 20, "height %d within box", oh);
	p = buf[(oh / 2) * ow + ow / 2];
	CHECK(A(p) == 255, "centre opaque, alpha %u", A(p));
	CHECK(R(p) > 180 && G(p) > 120 && B(p) < 110 && R(p) >= G(p),
	      "centre is yellow, got %u,%u,%u", R(p), G(p), B(p));
	p = buf[0];
	CHECK(A(p) < 40, "corner is transparent, alpha %u", A(p));
	for (i = 0; i < ow * oh; i++)	/* premultiplied: channel <= alpha */
		if (R(buf[i]) > A(buf[i]) + 1 || G(buf[i]) > A(buf[i]) + 1 ||
		    B(buf[i]) > A(buf[i]) + 1) {
			CHECK(0, "pixel %d not premultiplied", i);
			break;
		}
	free(buf);

	/* narrow cell and odd sizes never exceed the box */
	CHECK(emoji_render(0x1F600, 9, 20, &buf, &ow, &oh) == 0, "render 9x20");
	CHECK(ow == 9 && oh >= 7 && oh <= 9, "narrow cell %dx%d", ow, oh);
	free(buf);
	CHECK(emoji_render(0x1F600, 1, 1, &buf, &ow, &oh) == 0 &&
	      ow == 1 && oh == 1, "1x1 box");
	free(buf);
	CHECK(emoji_render(0x1F600, 64, 8, &buf, &ow, &oh) == 0 &&
	      ow <= 64 && oh == 8, "height limited %dx%d", ow, oh);
	free(buf);
	CHECK(emoji_render('A', 18, 20, &buf, &ow, &oh) < 0, "missing glyph fails");
	CHECK(emoji_render(0x1F600, 0, 20, &buf, &ow, &oh) < 0, "empty box fails");

	/* composite onto a drawable and verify the box is respected */
	win = XCreateSimpleWindow(dpy, RootWindow(dpy, scr), 0, 0, 64, 64, 0,
	                          0, 0);
	pm = XCreatePixmap(dpy, win, 64, 64, DefaultDepth(dpy, scr));
	gc = XCreateGC(dpy, pm, 0, NULL);
	XSetForeground(dpy, gc, bg);
	XFillRectangle(dpy, pm, gc, 0, 0, 64, 64);

	dst = emoji_dest(dpy, pm, DefaultVisual(dpy, scr));
	CHECK(dst != 0, "dest picture");
	CHECK(emoji_dest(dpy, pm, DefaultVisual(dpy, scr)) == dst,
	      "dest picture is cached");
	CHECK(emoji_draw(dpy, win, dst, 0x1F600, 10, 10, 18, 20) == 0, "draw");
	CHECK(emoji_draw(dpy, win, dst, 0x1F600, 10, 10, 18, 20) == 0,
	      "draw from cache");
	CHECK(emoji_draw(dpy, win, dst, 'A', 40, 10, 18, 20) < 0,
	      "missing glyph reports failure");
	CHECK(emoji_draw(dpy, win, dst, 'A', 40, 10, 18, 20) < 0,
	      "negative result is cached");
	XSync(dpy, False);

	im = XGetImage(dpy, pm, 0, 0, 64, 64, AllPlanes, ZPixmap);
	p = pix(im, 19, 20);
	CHECK(p != bg && ((p >> 16) & 0xff) > 150 && (p & 0xff) < 130,
	      "centre pixel painted yellow, got %06lx", (unsigned long)p);
	for (y = 0; y < 64; y++)
		for (x = 0; x < 64; x++)
			if ((x < 10 || x >= 28 || y < 10 || y >= 30) &&
			    pix(im, x, y) != bg) {
				CHECK(0, "pixel %d,%d outside box was touched", x, y);
				y = 64;
				break;
			}
	XDestroyImage(im);

	/* many distinct glyphs force a cache flush without breaking drawing */
	for (i = 0; i < EMOJI_CACHE + 20; i++)
		emoji_draw(dpy, win, dst, 0x1F600 + (i % 60), 0, 0, 10 + i % 7, 12);
	CHECK(emoji_draw(dpy, win, dst, 0x1F600, 10, 10, 18, 20) == 0,
	      "draw after flush");

	if ((ppm = getenv("EMOJI_TEST_PPM"))) {
		Pixmap sp = XCreatePixmap(dpy, win, 8 * 40, 48,
		                          DefaultDepth(dpy, scr));
		FILE *f;

		XSetForeground(dpy, gc, 0x1e1e2e);
		XFillRectangle(dpy, sp, gc, 0, 0, 8 * 40, 48);
		emoji_dest_reset(dpy);
		dst = emoji_dest(dpy, sp, DefaultVisual(dpy, scr));
		for (i = 0; i < 8; i++) {
			emoji_draw(dpy, win, dst, strip[i], i * 40 + 4, 4, 18, 20);
			emoji_draw(dpy, win, dst, strip[i], i * 40 + 4, 26, 9, 20);
		}
		XSync(dpy, False);
		im = XGetImage(dpy, sp, 0, 0, 8 * 40, 48, AllPlanes, ZPixmap);
		if ((f = fopen(ppm, "wb"))) {
			fprintf(f, "P6\n%d 48\n255\n", 8 * 40);
			for (y = 0; y < 48; y++)
				for (x = 0; x < 8 * 40; x++) {
					unsigned long q = pix(im, x, y);
					fputc((q >> 16) & 0xff, f);
					fputc((q >> 8) & 0xff, f);
					fputc(q & 0xff, f);
				}
			fclose(f);
		}
		XDestroyImage(im);
	}

	emoji_dest_reset(dpy);
	XCloseDisplay(dpy);
	printf("emoji_test: %d checks, %d failed\n", checks, failed);
	return failed ? 1 : 0;
}
