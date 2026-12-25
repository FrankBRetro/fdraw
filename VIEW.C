/* The paper on the screen: drawing, and what is under the mouse.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FDRAW.H"

int snap = 1, show_grid;

/* 90 dots are an inch, as on ST high; so a dot is 2.82 units */
int to_dots(DRAWING *d, long u)
{
    return (int)(u * d->zoom * 9 / 2540);
}

int to_units(DRAWING *d, long n)
{
    return (int)((n * 2540 + (n < 0 ? -1 : 1) * d->zoom * 9 / 2) / (d->zoom * 9));
}

int snapped(DRAWING *d, int v)
{
    int g = d->grid;
    if (!snap || g < 2)
    {
        return v;
    }
    return (v < 0 ? v - g / 2 : v + g / 2) / g * g;
}

/* the system's font has letters half as wide as they are high */
int text_wide(const OBJ *o)
{
    return (int)((long)strlen(o->text ? o->text : "") * o->look.size * 353 / 200);
}

/* ---- drawing ---- */

static DRAWING *dr;
static int by;                                  /* 0: to the screen */

static int X(int v)
{
    return by ? v / by : to_dots(dr, v);
}

static void line_look(const OBJ *o)
{
    int w = X(o->look.width);
    draw_color(o->look.line);
    draw_width(w);
    draw_dash(w > 1 ? 0 : o->look.dash);        /* the VDI has dashes only for thin lines */
}

/* wide lines with dashes are made of pieces */
static void stroke(const OBJ *o, int x0, int y0, int x1, int y1)
{
    static const char on[] = { 0, 12, 1, 8, 6 }, off[] = { 0, 4, 3, 4, 4 };
    int w = X(o->look.width), k = o->look.dash, dx = x1 - x0, dy = y1 - y0, len, i;
    if (!k || w < 2)
    {
        draw_line(x0, y0, x1, y1);
        return;
    }
    len = abs(dx) > abs(dy) ? abs(dx) + abs(dy) * 3 / 8 : abs(dy) + abs(dx) * 3 / 8;
    for (i = 0; i < len; )
    {
        int a = on[k] * w, e = i + a > len ? len : i + a;
        draw_line(x0 + (int)((long)dx * i / len), y0 + (int)((long)dy * i / len), x0 + (int)((long)dx * e / len), y0 + (int)((long)dy * e / len));
        i = e + (off[k] + 1) * w;
        if (k == 3 && i < len)                  /* and the dot between two dashes */
        {
            draw_line(x0 + (int)((long)dx * i / len), y0 + (int)((long)dy * i / len), x0 + (int)((long)dx * (i + 1) / len), y0 + (int)((long)dy * (i + 1) / len));
            i += (off[k] + 1) * w;
        }
    }
}

/* the tip is at x1, y1 */
static void arrow(const OBJ *o, int x0, int y0, int x1, int y1)
{
    int dx = x1 - x0, dy = y1 - y0, p[6], len = abs(dx) > abs(dy) ? abs(dx) + abs(dy) * 3 / 8 : abs(dy) + abs(dx) * 3 / 8, l = X(20 + 4 * o->look.width), w;
    if (!len)
    {
        return;
    }
    l = l < 6 ? 6 : l;
    w = l * 2 / 5;
    p[0] = x1;
    p[1] = y1;
    p[2] = x1 - (int)(((long)dx * l + (long)dy * w) / len);
    p[3] = y1 - (int)(((long)dy * l - (long)dx * w) / len);
    p[4] = x1 - (int)(((long)dx * l - (long)dy * w) / len);
    p[5] = y1 - (int)(((long)dy * l + (long)dx * w) / len);
    draw_pattern(SOLID);
    draw_shape(3, p);
}

/* the corners of a rounded box are quarters of a circle */
static int round_points(int x0, int y0, int x1, int y1, int *p)
{
    static const char part[] = { 0, 26, 50, 71, 87, 97, 100 };       /* sines of 0, 15... 90 degrees */
    int r = (x1 - x0 < y1 - y0 ? x1 - x0 : y1 - y0) / 4, i, k, n = 0;
    for (k = 0; k < 4; k++)
    {
        for (i = 0; i < 7; i++)
        {
            int s = r - r * part[i] / 100, c = r - r * part[6 - i] / 100;     /* from the corner */
            p[2 * n] = k == 0 ? x0 + c : k == 1 ? x1 - s : k == 2 ? x1 - c : x0 + s;
            p[2 * n + 1] = k == 0 ? y0 + s : k == 1 ? y0 + c : k == 2 ? y1 - s : y1 - c;
            n++;
        }
    }
    return n;
}

void paint(OBJ *o, DRAWING *d, int scale)
{
    static int p[260];
    int x0, y0, x1, y1, i, n;
    const LOOK *l = &o->look;
    dr = d;
    by = scale;
    x0 = X(o->x0);
    y0 = X(o->y0);
    x1 = X(o->x1);
    y1 = X(o->y1);
    switch (o->kind)
    {
        case O_LINE_:
            if (l->line >= 0)
            {
                line_look(o);
                stroke(o, x0, y0, x1, y1);
                draw_dash(0);
                if (l->arrow & 1)
                {
                    arrow(o, x0, y0, x1, y1);
                }
                if (l->arrow & 2)
                {
                    arrow(o, x1, y1, x0, y0);
                }
            }
            break;
        case O_BOX:
            if (l->fill >= 0)
            {
                draw_color(l->fill);
                draw_pattern(l->pattern);
                draw_box(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
            }
            if (l->line >= 0)
            {
                line_look(o);
                stroke(o, x0, y0, x1, y0);
                stroke(o, x1, y0, x1, y1);
                stroke(o, x1, y1, x0, y1);
                stroke(o, x0, y1, x0, y0);
            }
            break;
        case O_OVAL:
            if (l->fill >= 0)
            {
                draw_color(l->fill);
                draw_pattern(l->pattern);
                draw_oval(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
            }
            if (l->line >= 0)
            {
                line_look(o);
                draw_ring(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
            }
            break;
        case O_ROUND:
        case O_POLY:
        case O_CURVE:
            if (o->kind == O_ROUND)
            {
                n = round_points(x0, y0, x1, y1, p);
            }
            else
            {
                n = o->n > 127 ? 127 : o->n;
                for (i = 0; i < 2 * n; i++)
                {
                    p[i] = X(o->p[i]);
                }
            }
            if (l->fill >= 0 && o->kind != O_CURVE)
            {
                draw_color(l->fill);
                draw_pattern(l->pattern);
                draw_shape(n, p);
            }
            if (l->line >= 0)
            {
                line_look(o);
                for (i = 1; i < n; i++)
                {
                    stroke(o, p[2 * i - 2], p[2 * i - 1], p[2 * i], p[2 * i + 1]);
                }
                if (o->kind != O_CURVE)
                {
                    stroke(o, p[2 * n - 2], p[2 * n - 1], p[0], p[1]);
                }
                else if (n > 1)
                {
                    draw_dash(0);
                    if (l->arrow & 1)
                    {
                        arrow(o, p[2 * n - 4], p[2 * n - 3], p[2 * n - 2], p[2 * n - 1]);
                    }
                    if (l->arrow & 2)
                    {
                        arrow(o, p[2], p[3], p[0], p[1]);
                    }
                }
            }
            break;
        case O_TEXT_:
            i = y1 - y0;
            if (i < 5 && !by)                   /* too small to read: where it is */
            {
                draw_color(LIGHT_GREY);
                draw_box(x0, y0, x1 - x0, i < 1 ? 1 : i);
                break;
            }
            draw_color(l->line < 0 ? BLACK : l->line);
            draw_style(l->style);
            draw_size(i);
            draw_text(x0, y0, o->text ? o->text : "");
            draw_size(0);
            draw_style(PLAIN);
            break;
        case O_PICTURE:
            if (!by && (!o->image || image_width(o->image) != x1 - x0 + 1 || image_height(o->image) != y1 - y0 + 1))
            {
                image_free(o->image);
                o->image = image_scaled(o->text, x1 - x0 + 1, y1 - y0 + 1);
            }
            if (!by && o->image)
            {
                draw_image(x0, y0, o->image);
            }
            else
            {
                draw_color(BLACK);
                draw_frame(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
                draw_line(x0, y0, x1, y1);
                draw_line(x0, y1, x1, y0);
            }
            break;
    }
    draw_pattern(SOLID);
    draw_dash(0);
    draw_width(1);
}

/* the little squares around what is chosen; which: 0 to 7 clockwise from the top left */
static void handle(DRAWING *d, int which, int x0, int y0, int x1, int y1, int *x, int *y)
{
    static const char ax[] = { 0, 1, 2, 2, 2, 1, 0, 0 }, ay[] = { 0, 0, 0, 1, 2, 2, 2, 1 };
    *x = (to_dots(d, x0) * (2 - ax[which]) + to_dots(d, x1) * ax[which]) / 2;
    *y = (to_dots(d, y0) * (2 - ay[which]) + to_dots(d, y1) * ay[which]) / 2;
}

int handle_at(DRAWING *d, long px, long py)
{
    int x0, y0, x1, y1, i, x, y;
    if (!chosen_bounds(d, &x0, &y0, &x1, &y1))
    {
        return -1;
    }
    for (i = 0; i < 8; i++)
    {
        handle(d, i, x0, y0, x1, y1, &x, &y);
        if (px >= x - 4 && px <= x + 4 && py >= y - 4 && py <= y + 4)
        {
            return i;
        }
    }
    return -1;
}

void page_draw(FORM *f, CONTROL *c)
{
    DRAWING *d = D_OF(f);
    int ax, ay, aw, ah, i, w, h, x0, y0, x1, y1, x, y;
    (void)c;
    if (!d)
    {
        return;
    }
    w = to_dots(d, d->w);
    h = to_dots(d, d->h);
    draw_area(&ax, &ay, &aw, &ah);
    if (ax + aw > w || ay + ah > h)             /* beside the paper */
    {
        draw_color(app_colours < 16 ? BLACK : DARK_GREY);
        draw_pattern(app_colours < 16 ? 4 : SOLID);
        draw_box(w, 0, ax + aw - w, ay + ah);
        draw_box(0, h, w, ay + ah - h);
        draw_pattern(SOLID);
        draw_color(BLACK);
        draw_line(w, 0, w, h);
        draw_line(0, h, w, h);
    }
    if (show_grid && to_dots(d, d->grid) > 5)
    {
        draw_color(app_colours < 16 ? BLACK : LIGHT_GREY);
        for (y = (int)(to_units(d, ay) / d->grid) * d->grid; to_dots(d, y) < ay + ah && y < d->h; y += d->grid)
        {
            if (app_colours >= 16)
            {
                draw_line(ax < 0 ? 0 : ax, to_dots(d, y), ax + aw < w ? ax + aw : w - 1, to_dots(d, y));
                continue;
            }
            for (x = (int)(to_units(d, ax) / d->grid) * d->grid; to_dots(d, x) < ax + aw && x < d->w; x += d->grid)
            {
                draw_box(to_dots(d, x), to_dots(d, y), 1, 1);
            }
        }
        for (x = (int)(to_units(d, ax) / d->grid) * d->grid; app_colours >= 16 && to_dots(d, x) < ax + aw && x < d->w; x += d->grid)
        {
            draw_line(to_dots(d, x), ay < 0 ? 0 : ay, to_dots(d, x), ay + ah < h ? ay + ah : h - 1);
        }
    }
    for (i = 0; i < d->n; i++)
    {
        bounds(d->o[i], &x0, &y0, &x1, &y1);
        if (to_dots(d, x1) + 2 >= ax && to_dots(d, x0) - 2 < ax + aw && to_dots(d, y1) + 2 >= ay && to_dots(d, y0) - 2 < ay + ah)
        {
            paint(d->o[i], d, 0);
        }
    }
    if (chosen_bounds(d, &x0, &y0, &x1, &y1))
    {
        for (i = 0; i < 8; i++)
        {
            handle(d, i, x0, y0, x1, y1, &x, &y);
            draw_color(WHITE);
            draw_box(x - 3, y - 3, 7, 7);
            draw_color(BLACK);
            draw_frame(x - 3, y - 3, 7, 7);
        }
    }
}

void redraw_box(FORM *f, int x0, int y0, int x1, int y1)
{
    DRAWING *d = D_OF(f);
    int a = to_dots(d, x0) - 6, b = to_dots(d, y0) - 6;
    doc_redraw(f, a, b, to_dots(d, x1) + 7 - a, to_dots(d, y1) + 7 - b);
}

void size_page(FORM *f)
{
    DRAWING *d = D_OF(f);
    doc_size(f, to_dots(d, d->w) + 40, to_dots(d, d->h) + 40);
}

/* ---- what is there? ---- */

/* the square of the distance from a line */
static long away(int x, int y, int x0, int y0, int x1, int y1)
{
    long dx = x1 - x0, dy = y1 - y0, l = dx * dx + dy * dy, t;
    if (l)
    {
        t = (x - x0) * dx + (y - y0) * dy;
        if (t >= l)
        {
            x0 = x1;
            y0 = y1;
        }
        else if (t > 0)
        {
            x0 += (int)((long long)dx * t / l);
            y0 += (int)((long long)dy * t / l);
        }
    }
    dx = x - x0;
    dy = y - y0;
    return dx > 30000 || dy > 30000 ? 0x7fffffff : dx * dx + dy * dy;
}

static int touches(DRAWING *d, OBJ *o, int x, int y)
{
    int x0, y0, x1, y1, i, k, in = 0, near = to_units(d, 4) + o->look.width / 2;
    long far = (long)near * near;
    bounds(o, &x0, &y0, &x1, &y1);
    if (x < x0 - near || x > x1 + near || y < y0 - near || y > y1 + near)
    {
        return 0;
    }
    switch (o->kind)
    {
        case O_LINE_:
            return away(x, y, o->x0, o->y0, o->x1, o->y1) <= far;
        case O_TEXT_:
        case O_PICTURE:
            return 1;
        case O_OVAL:
        {
            long w = (o->x1 - o->x0) / 2 + near, h = (o->y1 - o->y0) / 2 + near, dx = x - (o->x0 + o->x1) / 2, dy = y - (o->y0 + o->y1) / 2, a, b;
            a = dx * 1000 / w;
            b = dy * 1000 / h;
            if (a * a + b * b > 1000000)
            {
                return 0;
            }
            if (o->look.fill >= 0 || w <= 2 * near || h <= 2 * near)
            {
                return 1;
            }
            a = dx * 1000 / (w - 2 * near);
            b = dy * 1000 / (h - 2 * near);
            return labs(a) > 1000 || labs(b) > 1000 || a * a + b * b >= 1000000;
        }
        case O_BOX:
        case O_ROUND:
            return o->look.fill >= 0 || x < o->x0 + near || x > o->x1 - near || y < o->y0 + near || y > o->y1 - near;
    }
    for (i = 0, k = o->n - 1; i < o->n; k = i++)
    {
        int ax = o->p[2 * i], ay = o->p[2 * i + 1], bx = o->p[2 * k], by_ = o->p[2 * k + 1];
        if ((i || o->kind == O_POLY) && away(x, y, ax, ay, bx, by_) <= far)
        {
            return 1;
        }
        if ((ay > y) != (by_ > y) && x < ax + (long)(bx - ax) * (y - ay) / (by_ - ay))
        {
            in = !in;
        }
    }
    return in && o->kind == O_POLY && o->look.fill >= 0;
}

OBJ *obj_at(DRAWING *d, int x, int y)
{
    int i;
    for (i = d->n - 1; i >= 0; i--)
    {
        if (touches(d, d->o[i], x, y))
        {
            return d->o[i];
        }
    }
    return NULL;
}
