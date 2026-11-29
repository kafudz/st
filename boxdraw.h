/* See LICENSE file for copyright and license details. */
/*
 * boxdraw.h - pixel-exact rendering of
 *
 *   U+2500..U+257F  box drawing   (light, heavy, double, dashed, arcs, diagonals)
 *   U+2580..U+259F  block elements (eighths, halves, quadrants, shades)
 *   U+2800..U+28FF  braille patterns
 *
 * Fonts draw these with anti-aliased outlines and rounded metrics, which
 * leaves hairline seams between cells and blurry junctions.  Here every
 * glyph is built from integer rectangles aligned to the cell grid, so
 * adjacent cells always meet exactly and lines stay crisp at any size.
 *
 * The code is independent of X11: the caller supplies a rectangle fill
 * callback.  This keeps it unit-testable without a display.
 */

#ifndef BOXDRAW_H
#define BOXDRAW_H

#include <math.h>

typedef void (*BoxFill)(void *ctx, int x, int y, int w, int h);

enum { BX_N = 0, BX_L = 1, BX_H = 2, BX_D = 3 };	/* none/light/heavy/double */

#define BX_MIN(a, b)	((a) < (b) ? (a) : (b))
#define BX_MAX(a, b)	((a) > (b) ? (a) : (b))

/* arm styles packed 2 bits each: left, right, up, down */
#define BX_A(l, r, u, d) \
	(unsigned char)(BX_##l | (BX_##r << 2) | (BX_##u << 4) | (BX_##d << 6))

/* indexed by (codepoint - 0x2500); order: left, right, up, down */
static const unsigned char bx_arms[128] = {
	/* 2500 */ BX_A(L,L,N,N), BX_A(H,H,N,N), BX_A(N,N,L,L), BX_A(N,N,H,H),
	/* 2504 */ BX_A(L,L,N,N), BX_A(H,H,N,N), BX_A(N,N,L,L), BX_A(N,N,H,H),
	/* 2508 */ BX_A(L,L,N,N), BX_A(H,H,N,N), BX_A(N,N,L,L), BX_A(N,N,H,H),
	/* 250C */ BX_A(N,L,N,L), BX_A(N,H,N,L), BX_A(N,L,N,H), BX_A(N,H,N,H),
	/* 2510 */ BX_A(L,N,N,L), BX_A(H,N,N,L), BX_A(L,N,N,H), BX_A(H,N,N,H),
	/* 2514 */ BX_A(N,L,L,N), BX_A(N,H,L,N), BX_A(N,L,H,N), BX_A(N,H,H,N),
	/* 2518 */ BX_A(L,N,L,N), BX_A(H,N,L,N), BX_A(L,N,H,N), BX_A(H,N,H,N),
	/* 251C */ BX_A(N,L,L,L), BX_A(N,H,L,L), BX_A(N,L,H,L), BX_A(N,L,L,H),
	/* 2520 */ BX_A(N,L,H,H), BX_A(N,H,H,L), BX_A(N,H,L,H), BX_A(N,H,H,H),
	/* 2524 */ BX_A(L,N,L,L), BX_A(H,N,L,L), BX_A(L,N,H,L), BX_A(L,N,L,H),
	/* 2528 */ BX_A(L,N,H,H), BX_A(H,N,H,L), BX_A(H,N,L,H), BX_A(H,N,H,H),
	/* 252C */ BX_A(L,L,N,L), BX_A(H,L,N,L), BX_A(L,H,N,L), BX_A(H,H,N,L),
	/* 2530 */ BX_A(L,L,N,H), BX_A(H,L,N,H), BX_A(L,H,N,H), BX_A(H,H,N,H),
	/* 2534 */ BX_A(L,L,L,N), BX_A(H,L,L,N), BX_A(L,H,L,N), BX_A(H,H,L,N),
	/* 2538 */ BX_A(L,L,H,N), BX_A(H,L,H,N), BX_A(L,H,H,N), BX_A(H,H,H,N),
	/* 253C */ BX_A(L,L,L,L), BX_A(H,L,L,L), BX_A(L,H,L,L), BX_A(H,H,L,L),
	/* 2540 */ BX_A(L,L,H,L), BX_A(L,L,L,H), BX_A(L,L,H,H), BX_A(H,L,H,L),
	/* 2544 */ BX_A(L,H,H,L), BX_A(H,L,L,H), BX_A(L,H,L,H), BX_A(H,H,H,L),
	/* 2548 */ BX_A(H,H,L,H), BX_A(H,L,H,H), BX_A(L,H,H,H), BX_A(H,H,H,H),
	/* 254C */ BX_A(L,L,N,N), BX_A(H,H,N,N), BX_A(N,N,L,L), BX_A(N,N,H,H),
	/* 2550 */ BX_A(D,D,N,N), BX_A(N,N,D,D), BX_A(N,D,N,L), BX_A(N,L,N,D),
	/* 2554 */ BX_A(N,D,N,D), BX_A(D,N,N,L), BX_A(L,N,N,D), BX_A(D,N,N,D),
	/* 2558 */ BX_A(N,D,L,N), BX_A(N,L,D,N), BX_A(N,D,D,N), BX_A(D,N,L,N),
	/* 255C */ BX_A(L,N,D,N), BX_A(D,N,D,N), BX_A(N,D,L,L), BX_A(N,L,D,D),
	/* 2560 */ BX_A(N,D,D,D), BX_A(D,N,L,L), BX_A(L,N,D,D), BX_A(D,N,D,D),
	/* 2564 */ BX_A(D,D,N,L), BX_A(L,L,N,D), BX_A(D,D,N,D), BX_A(D,D,L,N),
	/* 2568 */ BX_A(L,L,D,N), BX_A(D,D,D,N), BX_A(D,D,L,L), BX_A(L,L,D,D),
	/* 256C */ BX_A(D,D,D,D), BX_A(N,L,N,L), BX_A(L,N,N,L), BX_A(L,N,L,N),
	/* 2570 */ BX_A(N,L,L,N), BX_A(N,N,N,N), BX_A(N,N,N,N), BX_A(N,N,N,N),
	/* 2574 */ BX_A(L,N,N,N), BX_A(N,N,L,N), BX_A(N,L,N,N), BX_A(N,N,N,L),
	/* 2578 */ BX_A(H,N,N,N), BX_A(N,N,H,N), BX_A(N,H,N,N), BX_A(N,N,N,H),
	/* 257C */ BX_A(L,H,N,N), BX_A(N,N,L,H), BX_A(H,L,N,N), BX_A(N,N,H,L),
};

/* number of dashes for the dashed line glyphs, 0 for solid */
static int
bx_dashes(unsigned int u)
{
	if (u >= 0x2504 && u <= 0x2507) return 3;
	if (u >= 0x2508 && u <= 0x250b) return 4;
	if (u >= 0x254c && u <= 0x254f) return 2;
	return 0;
}

typedef struct {
	int n;		/* number of parallel strokes: 0, 1 or 2 */
	int o[2];	/* offset of each stroke along the perpendicular axis */
	int t;		/* stroke thickness */
} BoxLine;

static BoxLine
bx_line(int style, int size, int light)
{
	BoxLine b = { 0, { 0, 0 }, 0 };
	int g;

	if (style == BX_N)
		return b;
	if (style == BX_D) {
		g = BX_MAX(light, 2);
		/* match gap parity to the cell so the pair is exactly centred */
		if ((size - (2 * light + g)) & 1)
			g++;
		b.n = 2;
		b.t = light;
		b.o[0] = (size - (2 * light + g)) / 2;
		b.o[1] = b.o[0] + light + g;
	} else {
		b.n = 1;
		b.t = style == BX_H ? light * 2 : light;
		b.o[0] = (size - b.t) / 2;
	}
	return b;
}

static void
bx_rect(BoxFill fill, void *ctx, int x, int y, int w, int h)
{
	if (w > 0 && h > 0)
		fill(ctx, x, y, w, h);
}

/* outer edges of the structure formed by two arms on one axis */
static void
bx_extent(const BoxLine *a, const BoxLine *b, int fallback, int *lo, int *hi)
{
	const BoxLine *p[2];
	int i, found = 0;

	*lo = *hi = fallback;
	p[0] = a;
	p[1] = b;
	for (i = 0; i < 2; i++) {
		int l, h;

		if (!p[i]->n)
			continue;
		l = p[i]->o[0];
		h = p[i]->o[p[i]->n - 1] + p[i]->t;
		*lo = found ? BX_MIN(*lo, l) : l;
		*hi = found ? BX_MAX(*hi, h) : h;
		found = 1;
	}
}

static void
bx_dashed(unsigned int u, int arms, int cw, int ch, int light,
          BoxFill fill, void *ctx)
{
	int n = bx_dashes(u);
	int horizontal = (arms & 3) != 0;
	int style = horizontal ? (arms & 3) : ((arms >> 4) & 3);
	BoxLine b = bx_line(style, horizontal ? ch : cw, light);
	int len = horizontal ? cw : ch;
	int i, period = len / n, dash, start;

	dash = BX_MAX(1, period / 2);
	for (i = 0; i < n; i++) {
		start = i * len / n + (period - dash) / 2;
		if (horizontal)
			bx_rect(fill, ctx, start, b.o[0], dash, b.t);
		else
			bx_rect(fill, ctx, b.o[0], start, b.t, dash);
	}
}

static void
bx_lines(int arms, int cw, int ch, int light, BoxFill fill, void *ctx)
{
	int sl = arms & 3, sr = (arms >> 2) & 3;
	int su = (arms >> 4) & 3, sd = (arms >> 6) & 3;
	BoxLine hl = bx_line(sl, ch, light), hr = bx_line(sr, ch, light);
	BoxLine vu = bx_line(su, cw, light), vd = bx_line(sd, cw, light);
	int vlo, vhi, hlo, hhi, k, s, e, hasv = su || sd, hash = sl || sr;
	int vdbl = su == BX_D || sd == BX_D, hdbl = sl == BX_D || sr == BX_D;
	int vlast = BX_MAX(su == BX_D ? vu.o[1] : -1, sd == BX_D ? vd.o[1] : -1);
	int vfirst = BX_MIN(su == BX_D ? vu.o[0] + vu.t : cw,
	                    sd == BX_D ? vd.o[0] + vd.t : cw);
	int hlast = BX_MAX(sl == BX_D ? hl.o[1] : -1, sr == BX_D ? hr.o[1] : -1);
	int hfirst = BX_MIN(sl == BX_D ? hl.o[0] + hl.t : ch,
	                    sr == BX_D ? hr.o[0] + hr.t : ch);

	bx_extent(&vu, &vd, cw / 2, &vlo, &vhi);
	bx_extent(&hl, &hr, ch / 2, &hlo, &hhi);

	/* right arm */
	for (k = 0; k < hr.n; k++) {
		if (!hasv)
			s = cw / 2;
		else if (hr.n == 1)
			s = (su && sd && vdbl && !sl) ? vlast : vlo;
		else if ((k == 0 ? su : sd) == BX_N)
			s = vlo;
		else if ((k == 0 ? su : sd) == BX_D)
			s = (k == 0 ? vu : vd).o[1];
		else
			s = (k == 0 ? vu : vd).o[0];
		bx_rect(fill, ctx, s, hr.o[k], cw - s, hr.t);
	}
	/* left arm */
	for (k = 0; k < hl.n; k++) {
		if (!hasv)
			e = cw / 2;
		else if (hl.n == 1)
			e = (su && sd && vdbl && !sr) ? vfirst : vhi;
		else if ((k == 0 ? su : sd) == BX_N)
			e = vhi;
		else if ((k == 0 ? su : sd) == BX_D)
			e = (k == 0 ? vu : vd).o[0] + (k == 0 ? vu : vd).t;
		else
			e = (k == 0 ? vu : vd).o[0] + (k == 0 ? vu : vd).t;
		bx_rect(fill, ctx, 0, hl.o[k], e, hl.t);
	}
	/* down arm */
	for (k = 0; k < vd.n; k++) {
		if (!hash)
			s = ch / 2;
		else if (vd.n == 1)
			s = (sl && sr && hdbl && !su) ? hlast : hlo;
		else if ((k == 0 ? sl : sr) == BX_N)
			s = hlo;
		else if ((k == 0 ? sl : sr) == BX_D)
			s = (k == 0 ? hl : hr).o[1];
		else
			s = (k == 0 ? hl : hr).o[0];
		bx_rect(fill, ctx, vd.o[k], s, vd.t, ch - s);
	}
	/* up arm */
	for (k = 0; k < vu.n; k++) {
		if (!hash)
			e = ch / 2;
		else if (vu.n == 1)
			e = (sl && sr && hdbl && !sd) ? hfirst : hhi;
		else if ((k == 0 ? sl : sr) == BX_N)
			e = hhi;
		else if ((k == 0 ? sl : sr) == BX_D)
			e = (k == 0 ? hl : hr).o[0] + (k == 0 ? hl : hr).t;
		else
			e = (k == 0 ? hl : hr).o[0] + (k == 0 ? hl : hr).t;
		bx_rect(fill, ctx, vu.o[k], 0, vu.t, e);
	}
}

/* rounded corners: U+256D..U+2570 */
static void
bx_arc(unsigned int u, int cw, int ch, int light, BoxFill fill, void *ctx)
{
	int right = (u == 0x256d || u == 0x2570);	/* arm to the right */
	int down = (u == 0x256d || u == 0x256e);	/* arm downwards */
	BoxLine v = bx_line(BX_L, cw, light), h = bx_line(BX_L, ch, light);
	double cx = v.o[0] + v.t / 2.0, cy = h.o[0] + h.t / 2.0;
	double rx = right ? cw - cx : cx, ry = down ? ch - cy : cy;
	double r, a, px, py, ccx, ccy;
	int i, steps, t = light;

	/* keep the stroke inside the cell: leave half a stroke of room */
	r = BX_MIN(rx, ry) - t / 2.0;
	if (r < 1)
		r = 1;
	ccx = cx + (right ? r : -r);
	ccy = cy + (down ? r : -r);
	steps = (int)(r * 6) + 1;
	for (i = 0; i <= steps; i++) {
		a = (M_PI / 2) * i / steps;
		px = ccx - (right ? r : -r) * cos(a);
		py = ccy - (down ? r : -r) * sin(a);
		bx_rect(fill, ctx, (int)floor(px - t / 2.0 + 0.5),
		        (int)floor(py - t / 2.0 + 0.5), t, t);
	}
	/* straight parts */
	if (down)
		bx_rect(fill, ctx, v.o[0], (int)floor(ccy + 0.5), v.t,
		        ch - (int)floor(ccy + 0.5));
	else
		bx_rect(fill, ctx, v.o[0], 0, v.t, (int)floor(ccy + 0.5) + 1);
	if (right)
		bx_rect(fill, ctx, (int)floor(ccx + 0.5), h.o[0],
		        cw - (int)floor(ccx + 0.5), h.t);
	else
		bx_rect(fill, ctx, 0, h.o[0], (int)floor(ccx + 0.5) + 1, h.t);
}

static void
bx_diagonal(unsigned int u, int cw, int ch, int light, BoxFill fill, void *ctx)
{
	int y, x, w = light + 1;

	if (ch < 2)
		return;
	for (y = 0; y < ch; y++) {
		if (u == 0x2571 || u == 0x2573) {	/* / */
			x = (cw - w) * (ch - 1 - y) / (ch - 1);
			bx_rect(fill, ctx, x, y, w, 1);
		}
		if (u == 0x2572 || u == 0x2573) {	/* \ */
			x = (cw - w) * y / (ch - 1);
			bx_rect(fill, ctx, x, y, w, 1);
		}
	}
}

static void
bx_block(unsigned int u, int cw, int ch, BoxFill fill, void *ctx)
{
	int wl = (cw + 1) / 2, hu = (ch + 1) / 2;	/* left/upper halves */
	int n, x, y;
	/* quadrants: bit0 upper-left, bit1 upper-right, bit2 lower-left, bit3 lower-right */
	static const unsigned char quad[10] = {
		4, 8, 1, 13, 9, 7, 11, 2, 6, 14	/* U+2596..U+259F */
	};

	if (u == 0x2580) {
		bx_rect(fill, ctx, 0, 0, cw, hu);
	} else if (u >= 0x2581 && u <= 0x2588) {	/* lower n/8 */
		n = u - 0x2580;
		y = n == 4 ? hu : ch - (ch * n + 4) / 8;
		bx_rect(fill, ctx, 0, y, cw, ch - y);
	} else if (u >= 0x2589 && u <= 0x258f) {	/* left n/8 */
		n = 0x2590 - u;
		x = n == 4 ? wl : (cw * n + 4) / 8;
		bx_rect(fill, ctx, 0, 0, x, ch);
	} else if (u == 0x2590) {
		bx_rect(fill, ctx, wl, 0, cw - wl, ch);
	} else if (u >= 0x2591 && u <= 0x2593) {	/* shades: 25%, 50%, 75% */
		for (y = 0; y < ch; y++)
			for (x = 0; x < cw; x++) {
				int on;

				if (u == 0x2591)
					on = !(x & 1) && !(y & 1);
				else if (u == 0x2592)
					on = !((x + y) & 1);
				else
					on = !((x & 1) && (y & 1));
				if (on)
					bx_rect(fill, ctx, x, y, 1, 1);
			}
	} else if (u == 0x2594) {
		bx_rect(fill, ctx, 0, 0, cw, BX_MAX(1, ch / 8));
	} else if (u == 0x2595) {
		x = BX_MAX(1, cw / 8);
		bx_rect(fill, ctx, cw - x, 0, x, ch);
	} else if (u >= 0x2596 && u <= 0x259f) {
		n = quad[u - 0x2596];
		if (n & 1) bx_rect(fill, ctx, 0, 0, wl, hu);
		if (n & 2) bx_rect(fill, ctx, wl, 0, cw - wl, hu);
		if (n & 4) bx_rect(fill, ctx, 0, hu, wl, ch - hu);
		if (n & 8) bx_rect(fill, ctx, wl, hu, cw - wl, ch - hu);
	}
}

static void
bx_braille(unsigned int u, int cw, int ch, BoxFill fill, void *ctx)
{
	/* dot bit -> {column, row} */
	static const unsigned char pos[8][2] = {
		{0,0}, {0,1}, {0,2}, {1,0}, {1,1}, {1,2}, {0,3}, {1,3}
	};
	int dw = BX_MAX(1, (cw + 2) / 5), dh = BX_MAX(1, (ch + 4) / 10), i;
	int bits = u - 0x2800;

	for (i = 0; i < 8; i++) {
		if (!(bits & (1 << i)))
			continue;
		bx_rect(fill, ctx,
		        (2 * pos[i][0] + 1) * cw / 4 - dw / 2,
		        (2 * pos[i][1] + 1) * ch / 8 - dh / 2, dw, dh);
	}
}

static int
boxdraw_isbox(unsigned int u)
{
	return (u >= 0x2500 && u <= 0x259f) || (u >= 0x2800 && u <= 0x28ff);
}

/*
 * Draw rune u into a cw x ch cell whose top-left corner is (0,0).
 * Returns 1 if the rune was handled, 0 if the font should draw it.
 */
static int
boxdraw(unsigned int u, int cw, int ch, BoxFill fill, void *ctx)
{
	int light, arms;

	if (cw < 2 || ch < 2 || !boxdraw_isbox(u))
		return 0;

	light = BX_MAX(1, (BX_MIN(cw, ch / 2) + 4) / 8);

	if (u >= 0x2800) {
		bx_braille(u, cw, ch, fill, ctx);
	} else if (u >= 0x2580) {
		bx_block(u, cw, ch, fill, ctx);
	} else if (u >= 0x256d && u <= 0x2570) {
		bx_arc(u, cw, ch, light, fill, ctx);
	} else if (u >= 0x2571 && u <= 0x2573) {
		bx_diagonal(u, cw, ch, light, fill, ctx);
	} else {
		arms = bx_arms[u - 0x2500];
		if (bx_dashes(u))
			bx_dashed(u, arms, cw, ch, light, fill, ctx);
		else
			bx_lines(arms, cw, ch, light, fill, ctx);
	}
	return 1;
}

#endif /* BOXDRAW_H */
