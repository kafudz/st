/* See LICENSE file for copyright and license details. */
/*
 * emoji.h - full-colour emoji.
 *
 * Xft cannot scale colour bitmap fonts (Noto Color Emoji ships a single
 * 136x128 strike) and old versions crash on them, so colour glyphs bypass
 * it: the glyph is loaded through FreeType with FT_LOAD_COLOR, box-filtered
 * down to the terminal cell and composited with XRender.  Scaled glyphs are
 * kept in a small cache of server-side pictures, so redrawing is cheap.
 *
 * Which runes use the colour font is decided by the caller (x.c); this file
 * only knows how to look a glyph up and draw it.  It is deliberately free of
 * st types so it can be unit-tested (tests/emoji_test.c).
 */

#ifndef EMOJI_H
#define EMOJI_H

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include <fontconfig/fontconfig.h>
#include <X11/Xlib.h>
#include <X11/extensions/Xrender.h>

#define EMOJI_CACHE	256	/* scaled glyphs kept; flushed when full */
#define EMOJI_PPEM	128	/* pixel size used for scalable colour fonts */

typedef struct {
	uint32_t u;
	int w, h;		/* cell box the glyph was scaled for */
	int ow, oh;		/* scaled size; 0 = glyph cannot be drawn */
	Pixmap pm;
	Picture pic;
} EmojiEnt;

static FT_Library em_lib;
static FT_Face em_face;
static int em_ready;
static EmojiEnt em_cache[EMOJI_CACHE];
static int em_ncache;
static Drawable em_dstdraw;
static Picture em_dstpic;

/*
 * Code points that may be emoji.  The colour font itself decides whether it
 * has a glyph; this only keeps ASCII/Latin/CJK text away from the lookup.
 */
static int
emoji_candidate(uint32_t u)
{
	return (u >= 0x203C && u <= 0x3299) || (u >= 0x1F000 && u <= 0x1FAFF);
}

static int
emoji_has(uint32_t u)
{
	return em_ready && FT_Get_Char_Index(em_face, u) != 0;
}

/*
 * Find and open the colour font 'family' (a fontconfig family name).
 * Returns 0 on success, -1 if emoji support is unavailable: no XRender, font
 * not installed, or not a colour font.  Safe to call more than once.
 */
static int
emoji_init(Display *dpy, const char *family)
{
	int ev, er, idx = 0, i, best;
	FcPattern *pat, *m;
	FcResult res;
	FcChar8 *file;

	if (em_ready)
		return 0;
	if (!family || !*family)
		return -1;
	if (!XRenderQueryExtension(dpy, &ev, &er) ||
	    !XRenderFindStandardFormat(dpy, PictStandardARGB32))
		return -1;

	if (!(pat = FcPatternCreate()))
		return -1;
	FcPatternAddString(pat, FC_FAMILY, (const FcChar8 *)family);
#ifdef FC_COLOR
	FcPatternAddBool(pat, FC_COLOR, FcTrue);
#endif
	FcConfigSubstitute(NULL, pat, FcMatchPattern);
	FcDefaultSubstitute(pat);
	m = FcFontMatch(NULL, pat, &res);
	FcPatternDestroy(pat);
	if (!m)
		return -1;
	if (FcPatternGetString(m, FC_FILE, 0, &file) != FcResultMatch) {
		FcPatternDestroy(m);
		return -1;
	}
	FcPatternGetInteger(m, FC_INDEX, 0, &idx);

	if (FT_Init_FreeType(&em_lib)) {
		FcPatternDestroy(m);
		return -1;
	}
	if (FT_New_Face(em_lib, (const char *)file, idx & 0xffff, &em_face)) {
		FcPatternDestroy(m);
		FT_Done_FreeType(em_lib);
		return -1;
	}
	FcPatternDestroy(m);

	/* fontconfig falls back to any font if 'family' is missing */
	if (!FT_HAS_COLOR(em_face))
		goto fail;

	if (FT_IS_SCALABLE(em_face)) {
		if (FT_Set_Pixel_Sizes(em_face, 0, EMOJI_PPEM))
			goto fail;
	} else if (em_face->num_fixed_sizes > 0) {
		/* largest strike: best quality when scaled down */
		for (best = 0, i = 1; i < em_face->num_fixed_sizes; i++)
			if (em_face->available_sizes[i].height >
			    em_face->available_sizes[best].height)
				best = i;
		if (FT_Select_Size(em_face, best))
			goto fail;
	} else {
		goto fail;
	}

	em_ready = 1;
	return 0;
fail:
	FT_Done_Face(em_face);
	FT_Done_FreeType(em_lib);
	em_face = NULL;
	return -1;
}

/*
 * Render rune u scaled to fit inside a w x h box (aspect ratio kept) into a
 * newly allocated, premultiplied ARGB32 buffer.  Every destination pixel is
 * the area average of the source pixels it covers, which keeps small emoji
 * smooth.  Returns 0 and fills *buf (free()), *ow, *oh; -1 on failure.
 */
static int
emoji_render(uint32_t u, int w, int h, uint32_t **buf, int *ow, int *oh)
{
	FT_UInt idx;
	FT_Bitmap *bm;
	uint32_t *out;
	double s, sx, sy, x0, x1, y0, y1, wx, wy, wt, acc[4], area;
	int sw, sh, nw, nh, dx, dy, ix, iy, c;
	const unsigned char *row, *p;

	if (!em_ready || w < 1 || h < 1)
		return -1;
	if (!(idx = FT_Get_Char_Index(em_face, u)))
		return -1;
	if (FT_Load_Glyph(em_face, idx, FT_LOAD_COLOR | FT_LOAD_RENDER))
		return -1;
	bm = &em_face->glyph->bitmap;
	if (bm->pixel_mode != FT_PIXEL_MODE_BGRA || !bm->width || !bm->rows)
		return -1;

	sw = (int)bm->width;
	sh = (int)bm->rows;
	s = fmin((double)w / sw, (double)h / sh);
	nw = (int)lround(sw * s);
	nh = (int)lround(sh * s);
	if (nw < 1) nw = 1;
	if (nh < 1) nh = 1;
	if (nw > w) nw = w;
	if (nh > h) nh = h;
	sx = (double)sw / nw;
	sy = (double)sh / nh;

	if (!(out = calloc((size_t)nw * nh, sizeof(*out))))
		return -1;

	for (dy = 0; dy < nh; dy++) {
		y0 = dy * sy;
		y1 = y0 + sy;
		for (dx = 0; dx < nw; dx++) {
			x0 = dx * sx;
			x1 = x0 + sx;
			acc[0] = acc[1] = acc[2] = acc[3] = 0;
			for (iy = (int)y0; iy < y1 && iy < sh; iy++) {
				wy = fmin(iy + 1, y1) - fmax(iy, y0);
				row = bm->buffer + (bm->pitch >= 0 ?
				      (size_t)iy * bm->pitch :
				      (size_t)(sh - 1 - iy) * -bm->pitch);
				for (ix = (int)x0; ix < x1 && ix < sw; ix++) {
					wx = fmin(ix + 1, x1) - fmax(ix, x0);
					wt = wx * wy;
					p = row + 4 * ix;	/* B G R A */
					for (c = 0; c < 4; c++)
						acc[c] += wt * p[c];
				}
			}
			area = (x1 - x0) * (y1 - y0);
			out[dy * nw + dx] =
			    ((uint32_t)(acc[3] / area + 0.5) << 24) |
			    ((uint32_t)(acc[2] / area + 0.5) << 16) |
			    ((uint32_t)(acc[1] / area + 0.5) << 8) |
			     (uint32_t)(acc[0] / area + 0.5);
		}
	}
	*buf = out;
	*ow = nw;
	*oh = nh;
	return 0;
}

static void
emoji_cache_flush(Display *dpy)
{
	int i;

	for (i = 0; i < em_ncache; i++) {
		if (em_cache[i].pic)
			XRenderFreePicture(dpy, em_cache[i].pic);
		if (em_cache[i].pm)
			XFreePixmap(dpy, em_cache[i].pm);
	}
	em_ncache = 0;
}

/* Upload a rendered ARGB32 buffer as a server-side picture. */
static int
emoji_upload(Display *dpy, Drawable d, uint32_t *buf, int w, int h,
             Pixmap *pm, Picture *pic)
{
	XImage *img;
	GC gc;
	const uint16_t one = 1;

	*pm = XCreatePixmap(dpy, d, w, h, 32);
	if (!*pm)
		return -1;
	gc = XCreateGC(dpy, *pm, 0, NULL);
	img = XCreateImage(dpy, DefaultVisual(dpy, DefaultScreen(dpy)), 32,
	                   ZPixmap, 0, (char *)buf, w, h, 32, 0);
	if (!img) {
		XFreeGC(dpy, gc);
		XFreePixmap(dpy, *pm);
		*pm = 0;
		return -1;
	}
	img->byte_order = *(const unsigned char *)&one ? LSBFirst : MSBFirst;
	XPutImage(dpy, *pm, gc, img, 0, 0, 0, 0, w, h);
	XDestroyImage(img);	/* also frees buf */
	XFreeGC(dpy, gc);
	*pic = XRenderCreatePicture(dpy, *pm,
	        XRenderFindStandardFormat(dpy, PictStandardARGB32), 0, NULL);
	return 0;
}

/*
 * Draw rune u centred in the w x h cell box whose top-left corner is (x, y)
 * on the Picture dst.  d is any drawable on the same screen.  Never draws
 * outside the box, so no clipping is needed.  Returns 0 if drawn, -1 if the
 * glyph is unavailable (the caller may then draw something else).
 */
static int
emoji_draw(Display *dpy, Drawable d, Picture dst, uint32_t u,
           int x, int y, int w, int h)
{
	EmojiEnt *e = NULL;
	uint32_t *buf;
	int i, ow, oh;

	if (!em_ready || !dst)
		return -1;

	for (i = 0; i < em_ncache; i++)
		if (em_cache[i].u == u && em_cache[i].w == w &&
		    em_cache[i].h == h) {
			e = &em_cache[i];
			break;
		}

	if (!e) {
		if (em_ncache >= EMOJI_CACHE)
			emoji_cache_flush(dpy);
		e = &em_cache[em_ncache++];
		memset(e, 0, sizeof(*e));
		e->u = u;
		e->w = w;
		e->h = h;
		if (!emoji_render(u, w, h, &buf, &ow, &oh)) {
			if (emoji_upload(dpy, d, buf, ow, oh, &e->pm, &e->pic)) {
				free(buf);	/* upload failed: not owned by XImage */
			} else {
				e->ow = ow;
				e->oh = oh;
			}
		}
	}

	if (!e->ow)
		return -1;
	XRenderComposite(dpy, PictOpOver, e->pic, None, dst, 0, 0, 0, 0,
	                 x + (w - e->ow) / 2, y + (h - e->oh) / 2,
	                 e->ow, e->oh);
	return 0;
}

/*
 * Picture for the drawable the terminal renders into.  Recreated when the
 * drawable changes; call emoji_dest_reset() when it is freed.
 */
static Picture
emoji_dest(Display *dpy, Drawable d, Visual *vis)
{
	XRenderPictFormat *fmt;

	if (em_dstpic && em_dstdraw == d)
		return em_dstpic;
	if (em_dstpic)
		XRenderFreePicture(dpy, em_dstpic);
	em_dstpic = 0;
	em_dstdraw = d;
	if ((fmt = XRenderFindVisualFormat(dpy, vis)))
		em_dstpic = XRenderCreatePicture(dpy, d, fmt, 0, NULL);
	return em_dstpic;
}

static void
emoji_dest_reset(Display *dpy)
{
	if (em_dstpic)
		XRenderFreePicture(dpy, em_dstpic);
	em_dstpic = 0;
	em_dstdraw = 0;
}

#endif /* EMOJI_H */
