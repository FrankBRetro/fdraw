/* Drawings as PDF, for printing and for other computers.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FDRAW.H"

static const char *const rgb[16] = { "1 1 1", "0 0 0", "1 0 0", "0 .8 0", "0 0 1", "0 .8 .8", "1 .9 0", "1 0 1", ".8 .8 .8", ".5 .5 .5", ".6 0 0", "0 .5 0", "0 0 .6", "0 .5 .5", ".6 .5 0", ".6 0 .6" };
static FILE *f;
static long places[80];
static int nobj, high;

static int begin(void)
{
    places[nobj] = ftell(f);
    fprintf(f, "%d 0 obj\n", ++nobj);
    return nobj;
}

/* patterns become the colour, thinned with white */
static void colour(int c, int pattern, const char *op)
{
    int k = pattern ? 9 - pattern : 0, i;
    const char *s = rgb[c & 15];
    char *e;
    for (i = 0; i < 3; i++)
    {
        int v = (int)(strtod(s, &e) * 1000 + 0.5);
        s = e;
        v += (1000 - v) * k / 9;
        fprintf(f, "%d.%03d ", v / 1000, v % 1000);
    }
    fprintf(f, "%s\n", op);
}

static int Y(int y)
{
    return high - y;
}

static void line_look(const LOOK *l)
{
    static const char *const dash[] = { "", "%d %d", "%d %d", "%d %d %d %d", "%d %d" };
    int w = l->width, k = l->dash;
    colour(l->line, 0, "RG");
    fprintf(f, "%d w [", w);
    if (k)
    {
        fprintf(f, dash[k], k == 1 ? 12 * w : k == 2 ? w : k == 3 ? 8 * w : 6 * w, k == 1 ? 5 * w : k == 2 ? 4 * w : 5 * w, w, 5 * w);
    }
    fputs("] 0 d\n", f);
}

static void tip(const LOOK *l, int x0, int y0, int x1, int y1)
{
    double dx = x1 - x0, dy = y1 - y0, len = sqrt(dx * dx + dy * dy), a = 20 + 4 * l->width, w = a * 2 / 5;
    if (len > 0)
    {
        colour(l->line, 0, "rg");
        fprintf(f, "%d %d m %d %d l %d %d l f\n", x1, Y(y1), (int)(x1 - (dx * a + dy * w) / len), Y((int)(y1 - (dy * a - dx * w) / len)), (int)(x1 - (dx * a - dy * w) / len), Y((int)(y1 - (dy * a + dx * w) / len)));
    }
}

/* an oval, or the corners of a box: k is how far the curve's helpers are from the corner */
static void curve(int cx, int cy, int rx, int ry, int first)
{
    int kx = rx * 552L / 1000, ky = ry * 552L / 1000;
    (void)first;
    fprintf(f, "%d %d m %d %d %d %d %d %d c ", cx - rx, Y(cy), cx - rx, Y(cy - ky), cx - kx, Y(cy - ry), cx, Y(cy - ry));
    fprintf(f, "%d %d %d %d %d %d c ", cx + kx, Y(cy - ry), cx + rx, Y(cy - ky), cx + rx, Y(cy));
    fprintf(f, "%d %d %d %d %d %d c ", cx + rx, Y(cy + ky), cx + kx, Y(cy + ry), cx, Y(cy + ry));
    fprintf(f, "%d %d %d %d %d %d c h ", cx - kx, Y(cy + ry), cx - rx, Y(cy + ky), cx - rx, Y(cy));
}

/* the Atari's letters above 127 as those of PDF's WinAnsi */
static int letter(int c)
{
    static const unsigned char win[] = { 0xc7, 0xfc, 0xe9, 0xe2, 0xe4, 0xe0, 0xe5, 0xe7, 0xea, 0xeb, 0xe8, 0xef, 0xee, 0xec, 0xc4, 0xc5, 0xc9, 0xe6, 0xc6, 0xf4, 0xf6, 0xf2, 0xfb, 0xf9, 0xff, 0xd6, 0xdc, 0xa2, 0xa3, 0xa5, 0xdf, 0x83, 0xe1, 0xed, 0xf3, 0xfa, 0xf1, 0xd1 };
    return c < 128 ? c : c < 128 + sizeof win ? win[c - 128] : c == 0xf8 ? 0xb0 : c == 0xdd ? 0xa7 : c == 0xbd ? 0xa9 : '?';
}

int to_pdf(DRAWING *d, const char *path)
{
    static const char *const fonts[] = { "Courier", "Courier-Bold", "Courier-Oblique", "Courier-BoldOblique" };
    int i, k, page, body, font[4], pic[30], npic = 0, fill, line, bad;
    long from, size, xref;
    f = fopen(path, "wb");
    if (!f)
    {
        return 0;
    }
    nobj = 0;
    high = d->h;
    fputs("%PDF-1.4\n%\342\343\317\323\n", f);
    begin();                                    /* 1 the catalogue, 2 the pages */
    fputs("<< /Type /Catalog /Pages 2 0 R >>\nendobj\n", f);
    begin();
    fputs("<< /Type /Pages /Kids [3 0 R] /Count 1 >>\nendobj\n", f);
    page = 3;
    nobj = 3;                                   /* the page comes last, when we know what is on it */
    for (i = 0; i < 4; i++)
    {
        font[i] = begin();
        fprintf(f, "<< /Type /Font /Subtype /Type1 /BaseFont /%s /Encoding /WinAnsiEncoding >>\nendobj\n", fonts[i]);
    }
    for (i = 0; i < d->n; i++)                  /* the pictures */
    {
        OBJ *o = d->o[i];
        int w, h;
        char *dots;
        long n;
        o->group = o->group;
        if (o->kind != O_PICTURE || npic == 30 || (dots = image_read(o->text, &w, &h)) == NULL)
        {
            continue;
        }
        pic[npic++] = begin();
        fprintf(f, "<< /Type /XObject /Subtype /Image /Width %d /Height %d /BitsPerComponent 4 /ColorSpace [/Indexed /DeviceRGB 15 <FFFFFF000000FF000000CC000000FF00CCCCFFE600FF00FFCCCCCC808080990000008000000099008080998000990099>] /Filter /ASCIIHexDecode /Length %ld >>\nstream\n", w, h, (long)h * (((w + 1) & ~1) + 1) + 2);
        for (n = 0; n < (long)w * h; n++)
        {
            fputc("0123456789ABCDEF"[dots[n] & 15], f);
            if (n % w == w - 1)
            {
                fputs(w & 1 ? "0\n" : "\n", f);
            }
        }
        fputs(">\n\nendstream\nendobj\n", f);
        free(dots);
    }
    body = begin();
    fprintf(f, "<< /Length %d 0 R >>\nstream\n", body + 1);
    from = ftell(f);
    fputs(".28346 0 0 .28346 0 0 cm 1 j 1 J\n", f);     /* a tenth of a millimetre */
    npic = 0;
    for (i = 0; i < d->n; i++)
    {
        OBJ *o = d->o[i];
        const LOOK *l = &o->look;
        const char *how;
        fill = l->fill >= 0 && o->kind != O_LINE_ && o->kind != O_CURVE;
        line = l->line >= 0;
        how = fill && line ? "B\n" : fill ? "f\n" : "S\n";
        if (o->kind == O_TEXT_)
        {
            const char *s;
            colour(line ? l->line : BLACK, 0, "rg");
            k = (l->style & BOLD ? 1 : 0) + (l->style & ITALIC ? 2 : 0);
            /* Courier's letters are 0.6 of the size wide; ours half as wide as they are high: the size is stretched to fit */
            fprintf(f, "BT /F%d %d Tf 83 Tz %d %d Td (", k, o->y1 - o->y0, o->x0, Y(o->y0 + (o->y1 - o->y0) * 13 / 16));
            for (s = o->text; s && *s; s++)
            {
                int c = letter(*s & 255);
                fprintf(f, c == '(' || c == ')' || c == '\\' ? "\\%c" : c > 126 ? "\\%03o" : "%c", c);
            }
            fputs(") Tj ET\n", f);
            continue;
        }
        if (o->kind == O_PICTURE)
        {
            int w, h;
            char *dots = npic < 30 ? image_read(o->text, &w, &h) : NULL;
            if (dots)
            {
                free(dots);
                fprintf(f, "q %d 0 0 %d %d %d cm /I%d Do Q\n", o->x1 - o->x0, o->y1 - o->y0, o->x0, Y(o->y1), npic++);
            }
            continue;
        }
        if (!fill && !line)
        {
            continue;
        }
        if (fill)
        {
            colour(l->fill, l->pattern, "rg");
        }
        if (line)
        {
            line_look(l);
        }
        switch (o->kind)
        {
            case O_LINE_:
                fprintf(f, "%d %d m %d %d l S\n", o->x0, Y(o->y0), o->x1, Y(o->y1));
                if (l->arrow & 1)
                {
                    tip(l, o->x0, o->y0, o->x1, o->y1);
                }
                if (l->arrow & 2)
                {
                    tip(l, o->x1, o->y1, o->x0, o->y0);
                }
                break;
            case O_BOX:
                fprintf(f, "%d %d %d %d re %s", o->x0, Y(o->y1), o->x1 - o->x0, o->y1 - o->y0, how);
                break;
            case O_OVAL:
                curve((o->x0 + o->x1) / 2, (o->y0 + o->y1) / 2, (o->x1 - o->x0) / 2, (o->y1 - o->y0) / 2, 1);
                fputs(how, f);
                break;
            case O_ROUND:
            {
                int r = (o->x1 - o->x0 < o->y1 - o->y0 ? o->x1 - o->x0 : o->y1 - o->y0) / 4, q = r * 448L / 1000, a = o->x0, b = o->x1, c = Y(o->y0), e = Y(o->y1);
                fprintf(f, "%d %d m %d %d l %d %d %d %d %d %d c ", a + r, c, b - r, c, b - q, c, b, c - q, b, c - r);
                fprintf(f, "%d %d l %d %d %d %d %d %d c ", b, e + r, b, e + q, b - q, e, b - r, e);
                fprintf(f, "%d %d l %d %d %d %d %d %d c ", a + r, e, a + q, e, a, e + q, a, e + r);
                fprintf(f, "%d %d l %d %d %d %d %d %d c h %s", a, c - r, a, c - q, a + q, c, a + r, c, how);
                break;
            }
            default:
                for (k = 0; k < o->n; k++)
                {
                    fprintf(f, "%d %d %c ", o->p[2 * k], Y(o->p[2 * k + 1]), k ? 'l' : 'm');
                }
                fputs(o->kind == O_POLY ? "h " : "", f);
                fputs(how, f);
                if (o->kind == O_CURVE && o->n > 1)
                {
                    k = o->n - 1;
                    if (l->arrow & 1)
                    {
                        tip(l, o->p[2 * k - 2], o->p[2 * k - 1], o->p[2 * k], o->p[2 * k + 1]);
                    }
                    if (l->arrow & 2)
                    {
                        tip(l, o->p[2], o->p[3], o->p[0], o->p[1]);
                    }
                }
        }
    }
    size = ftell(f) - from;
    fputs("endstream\nendobj\n", f);
    begin();
    fprintf(f, "%ld\nendobj\n", size);
    k = nobj;
    nobj = page - 1;
    begin();
    fprintf(f, "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 %ld %ld] /Contents %d 0 R /Resources << /Font <<", (d->w * 28346L + 50000) / 100000, (d->h * 28346L + 50000) / 100000, body);
    for (i = 0; i < 4; i++)
    {
        fprintf(f, " /F%d %d 0 R", i, font[i]);
    }
    fputs(" >> /XObject <<", f);
    for (i = 0; i < npic; i++)
    {
        fprintf(f, " /I%d %d 0 R", i, pic[i]);
    }
    fputs(" >> >> >>\nendobj\n", f);
    nobj = k;
    xref = ftell(f);
    fprintf(f, "xref\n0 %d\n0000000000 65535 f \n", nobj + 1);
    for (i = 0; i < nobj; i++)
    {
        fprintf(f, "%010ld 00000 n \n", places[i]);
    }
    fprintf(f, "trailer\n<< /Size %d /Root 1 0 R >>\nstartxref\n%ld\n%%%%EOF\n", nobj + 1, xref);
    bad = ferror(f);
    return !fclose(f) && !bad;
}
