/* Drawings as texts (.FDR), and GEM metafiles, which most drawing and publishing programs of the Atari know.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE)
 *
 *     FDRAW 1 2100 2970 50                                    the paper in tenths of a millimetre, and the grid
 *     B 0 100 200 600 400 1 -1 0 3 0 0 12 0                   kind, group, x0 y0 x1 y1, line, fill, pattern, width, dash, arrow, size, style
 *     P 0 ... 3 100 100 200 200 100 300                       points: how many, x y
 *     T 0 ... "What it says"                                  texts, and the paths of pictures */
#include "FDRAW.H"

typedef struct OUT
{
    char *b;
    long n, room;
    int bad;
} OUT;

static void out(OUT *o, const char *s)
{
    int n = strlen(s);
    if (o->n + n + 1 > o->room)
    {
        char *q = realloc(o->b, o->room = (o->room + n) * 3 / 2 + 1000);
        if (!q)
        {
            o->bad = 1;
            return;
        }
        o->b = q;
    }
    strcpy(o->b + o->n, s);
    o->n += n;
}

char *as_text(DRAWING *d, int only, long *size)
{
    OUT o;
    char b[160];
    int i, k;
    memset(&o, 0, sizeof o);
    sprintf(b, "FDRAW 1 %d %d %d\r\n", d->w, d->h, d->grid);
    out(&o, b);
    for (i = 0; i < d->n; i++)
    {
        OBJ *q = d->o[i];
        const LOOK *l = &q->look;
        if (only && !q->chosen)
        {
            continue;
        }
        sprintf(b, "%c %d %d %d %d %d %d %d %d %d %d %d %d %d", q->kind, q->group, q->x0, q->y0, q->x1, q->y1, l->line, l->fill, l->pattern, l->width, l->dash, l->arrow, l->size, l->style);
        out(&o, b);
        if (q->n)
        {
            sprintf(b, " %d", q->n);
            out(&o, b);
            for (k = 0; k < q->n; k++)
            {
                sprintf(b, " %d %d", q->p[2 * k], q->p[2 * k + 1]);
                out(&o, b);
            }
        }
        if (q->text)
        {
            out(&o, " \"");
            out(&o, q->text);
            out(&o, "\"");
        }
        out(&o, "\r\n");
    }
    if (o.bad)
    {
        free(o.b);
        return NULL;
    }
    *size = o.n;
    return o.b;
}

int from_text(DRAWING *d, char *t, int add)
{
    char *q, *e;
    int v[13], i, most = 0;
    if (strncmp(t, "FDRAW 1 ", 8))
    {
        return 0;
    }
    q = t + 8;
    for (i = 0; i < 3; i++)
    {
        v[i] = strtol(q, &q, 10);
    }
    if (!add)
    {
        drawing_empty(d);
        d->w = v[0] < 100 ? 2100 : v[0];
        d->h = v[1] < 100 ? 2970 : v[1];
        d->grid = v[2] < 1 ? 50 : v[2];
    }
    q += strcspn(q, "\r\n");
    for (; *q; q = e)
    {
        OBJ *o;
        int kind;
        while (*q == '\r' || *q == '\n')
        {
            q++;
        }
        e = q + strcspn(q, "\r\n");
        kind = *q;
        if (!strchr("LBROPCTI", kind) || !kind || q[1] != ' ')
        {
            continue;
        }
        q++;
        for (i = 0; i < 13; i++)
        {
            v[i] = strtol(q, &q, 10);
        }
        o = obj_new(d, kind, v[1], v[2], v[3], v[4]);
        if (!o)
        {
            return 0;
        }
        o->group = v[0] ? v[0] + (add ? d->groups : 0) : 0;
        most = v[0] > most ? v[0] : most;
        o->look.line = v[5];
        o->look.fill = v[6];
        o->look.pattern = v[7];
        o->look.width = v[8];
        o->look.dash = v[9];
        o->look.arrow = v[10];
        o->look.size = v[11] ? v[11] : 12;
        o->look.style = v[12];
        o->chosen = add;
        if (kind == O_POLY || kind == O_CURVE)
        {
            int n = strtol(q, &q, 10);
            short *p;
            if (n < 1 || n > 127 || (p = malloc(n * 4L)) == NULL)
            {
                d->n--;
                obj_free(o);
                continue;
            }
            for (i = 0; i < 2 * n; i++)
            {
                p[i] = strtol(q, &q, 10);
            }
            o->p = p;
            o->n = n;
            obj_box(o);
        }
        else if (kind == O_TEXT_ || kind == O_PICTURE)
        {
            while (*q == ' ')
            {
                q++;
            }
            q += *q == '"';
            i = e - q;
            while (i > 0 && q[i-1] != '"')
            {
                i--;
            }
            i = i > 0 ? i - 1 : 0;
            o->text = malloc(i + 1);
            if (o->text)
            {
                memcpy(o->text, q, i);
                o->text[i] = 0;
            }
            if (kind == O_TEXT_)
            {
                obj_box(o);
            }
        }
    }
    d->groups = add ? d->groups + most : most > d->groups ? most : d->groups;
    return 1;
}

/* ---- GEM metafiles ---- */

int to_meta(DRAWING *d, const char *path, int only)
{
    int x0 = 0, y0 = 0, x1 = d->w, y1 = d->h, i, ok;
    if (only)
    {
        int first = 1, a, b, c, e;
        for (i = 0; i < d->n; i++)
        {
            if (d->o[i]->chosen)
            {
                bounds(d->o[i], &a, &b, &c, &e);
                x0 = first || a < x0 ? a : x0;
                y0 = first || b < y0 ? b : y0;
                x1 = first || c > x1 ? c : x1;
                y1 = first || e > y1 ? e : y1;
                first = 0;
            }
        }
    }
    meta_size(x1 - x0 + 1, y1 - y0 + 1);        /* the numbers in the file are tenths of a millimetre */
    if (!meta_begin(path, x1 - x0 + 1, y1 - y0 + 1))
    {
        return 0;
    }
    for (i = 0; i < d->n; i++)
    {
        if (!only || d->o[i]->chosen)
        {
            move_by(d->o[i], -x0, -y0);
            paint(d->o[i], d, 1);
            move_by(d->o[i], x0, y0);
        }
    }
    ok = meta_end();
    return ok;
}

/* what the VDI is told, one call after another, becomes our things again */
static META *mf;
static int left, top;
static long mw, mh;                             /* the drawing's size in units */

static int MX(int x)
{
    return left + (int)((long long)(x - mf->x0) * mw / (mf->x1 - mf->x0));
}

static int MY(int y)
{
    return top + (int)((long long)(y - mf->y0) * mh / (mf->y1 - mf->y0));
}

int from_meta(DRAWING *d, META *m, int x, int y)
{
    static short p[256];
    METAITEM i;
    LOOK now = { BLACK, -1, 0, 3, 0, 0, 12, 0 };
    long at = 0;
    int k, n = 0, fill = 1, inside = 1, style = 1, text = 1, edge = 1, arrow = 0, middle = 0, down = 0;
    OBJ *o;
    mf = m;
    left = x;
    top = y;
    mw = m->w * 254L / 90;
    mh = m->h * 254L / 90;
    d->groups++;
    while (meta_next(m, &at, &i))
    {
        const short *q = i.point;
        int v = i.nint ? i.num[0] : 0;
        o = NULL;
        switch (i.op)
        {
            case 17: now.line = v & 15; break;
            case 25: fill = v & 15; break;
            case 23: inside = v; break;
            case 24: style = v; break;
            case 22: text = v & 15; break;
            case 104: edge = v; break;
            case 15: now.dash = v == 1 ? 0 : v == 2 ? 1 : v == 3 ? 2 : v == 4 ? 3 : 4; break;
            case 16: now.width = abs((int)((long)q[0] * mw / (m->x1 - m->x0))); now.width = now.width < 1 ? 1 : now.width; break;
            case 108: arrow = v == 1 || (i.nint > 1 && i.num[1] == 1); break;
            case 106: now.style = v & (BOLD | ITALIC | UNDERLINED); break;
            case 39: middle = v; down = i.nint > 1 ? i.num[1] : 0; break;
            case 12: now.size = abs((int)((long)q[1] * mh / (m->y1 - m->y0))) * 100L / 353 * 16 / 13; break;
            case 6:
            case 9:
                if (i.npoint < 2)
                {
                    break;
                }
                if (i.op == 6 && i.npoint == 2)
                {
                    o = obj_new(d, O_LINE_, MX(q[0]), MY(q[1]), MX(q[2]), MY(q[3]));
                }
                else
                {
                    int all = i.npoint > 127 ? 127 : i.npoint, closed = q[0] == q[2 * all - 2] && q[1] == q[2 * all - 1];
                    for (k = 0; k < all; k++)
                    {
                        p[2 * k] = MX(q[2 * k]);
                        p[2 * k + 1] = MY(q[2 * k + 1]);
                    }
                    all -= closed && all > 2;
                    o = obj_new(d, i.op == 9 || closed ? O_POLY : O_CURVE, 0, 0, 0, 0);
                    if (o && !obj_points(o, p, all))
                    {
                        d->n--;
                        obj_free(o);
                        o = NULL;
                    }
                }
                break;
            case 114:
                o = obj_new(d, O_BOX, MX(q[0]), MY(q[1]), MX(q[2]), MY(q[3]));
                break;
            case 11:
                if (i.sub == 1 && i.npoint > 1)
                {
                    o = obj_new(d, O_BOX, MX(q[0]), MY(q[1]), MX(q[2]), MY(q[3]));
                }
                else if (i.sub == 8 || i.sub == 9)
                {
                    o = obj_new(d, O_ROUND, MX(q[0]), MY(q[1]), MX(q[2]), MY(q[3]));
                }
                else if (i.sub == 4 || i.sub == 5 || (i.sub == 6 && i.nint > 1 && i.num[1] - i.num[0] >= 3600))
                {
                    int rx = i.sub == 4 ? q[4] : q[2], ry = i.sub == 4 ? 0 : q[3];
                    rx = abs((int)((long)rx * mw / (m->x1 - m->x0)));
                    ry = i.sub == 4 ? rx : abs((int)((long)ry * mh / (m->y1 - m->y0)));
                    o = obj_new(d, O_OVAL, MX(q[0]) - rx, MY(q[1]) - ry, MX(q[0]) + rx, MY(q[1]) + ry);
                }
                break;
            case 8:
                if (i.nint < 1)
                {
                    break;
                }
                o = obj_new(d, O_TEXT_, MX(q[0]), MY(q[1]), 0, 0);
                if (o && (o->text = malloc(i.nint + 1)) != NULL)
                {
                    for (k = 0; k < i.nint; k++)
                    {
                        o->text[k] = i.num[k];
                    }
                    o->text[k] = 0;
                }
                break;
        }
        if (!o)
        {
            continue;
        }
        o->look = now;
        o->look.arrow = i.op == 6 ? arrow : 0;
        o->look.fill = -1;
        if (i.op == 9 || i.op == 114 || (i.op == 11 && i.sub != 6 && i.sub != 8))       /* the filled ones */
        {
            o->look.fill = inside ? fill : -1;
            o->look.pattern = inside == 2 ? style > 8 ? 8 : style < 1 ? 1 : style : 0;
            o->look.line = edge && i.op != 114 ? fill : -1;
            o->look.width = 1;
            o->look.dash = 0;
        }
        if (i.op == 8)
        {
            o->look.line = text;
            o->look.size = now.size < 4 ? 4 : now.size;
            obj_box(o);
            move_by(o, middle == 1 ? -(o->x1 - o->x0) / 2 : middle == 2 ? o->x0 - o->x1 : 0, down == 0 ? -(o->y1 - o->y0) * 13 / 16 : down == 3 || down == 4 ? o->y0 - o->y1 : 0);
        }
        if (o->kind != O_LINE_ && o->x0 > o->x1)
        {
            k = o->x0;
            o->x0 = o->x1;
            o->x1 = k;
        }
        if (o->kind != O_LINE_ && o->y0 > o->y1)
        {
            k = o->y0;
            o->y0 = o->y1;
            o->y1 = k;
        }
        o->group = d->groups;
        o->chosen = 1;
        n++;
    }
    return n;
}

int export_to(DRAWING *d, const char *path)
{
    const char *e = strrchr(path, '.');
    return e && !stricmp(e, ".PDF") ? to_pdf(d, path) : to_meta(d, path, 0);
}
