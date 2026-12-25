/* The things in a drawing, and what can be done with those that are chosen.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FDRAW.H"

LOOK look = { BLACK, -1, 0, 3, 0, 0, 12, 0 };

OBJ *obj_new(DRAWING *d, int kind, int x0, int y0, int x1, int y1)
{
    OBJ *o = calloc(1, sizeof *o), **p;
    if (!o)
    {
        return NULL;
    }
    if (d->n == d->room)
    {
        p = realloc(d->o, (d->room + 40) * sizeof *p);
        if (!p)
        {
            free(o);
            return NULL;
        }
        d->o = p;
        d->room += 40;
    }
    d->o[d->n++] = o;
    o->kind = kind;
    o->x0 = x0;
    o->y0 = y0;
    o->x1 = x1;
    o->y1 = y1;
    o->look = look;
    return o;
}

void obj_free(OBJ *o)
{
    free(o->p);
    free(o->text);
    image_free(o->image);
    free(o);
}

void drawing_empty(DRAWING *d)
{
    while (d->n)
    {
        obj_free(d->o[--d->n]);
    }
}

int obj_points(OBJ *o, const short *p, int n)
{
    short *q = malloc(n * 4L);
    if (!q)
    {
        return 0;
    }
    memcpy(q, p, n * 4L);
    free(o->p);
    o->p = q;
    o->n = n;
    obj_box(o);
    return 1;
}

void obj_box(OBJ *o)
{
    int i;
    if (o->kind == O_TEXT_)
    {
        o->x1 = o->x0 + text_wide(o);
        o->y1 = o->y0 + o->look.size * 353L / 100;
        return;
    }
    if (!o->n)
    {
        return;
    }
    o->x0 = o->x1 = o->p[0];
    o->y0 = o->y1 = o->p[1];
    for (i = 1; i < o->n; i++)
    {
        int x = o->p[2 * i], y = o->p[2 * i + 1];
        o->x0 = x < o->x0 ? x : o->x0;
        o->x1 = x > o->x1 ? x : o->x1;
        o->y0 = y < o->y0 ? y : o->y0;
        o->y1 = y > o->y1 ? y : o->y1;
    }
}

void bounds(const OBJ *o, int *x0, int *y0, int *x1, int *y1)
{
    int half = o->look.line >= 0 && o->kind != O_TEXT_ && o->kind != O_PICTURE ? o->look.width / 2 + 1 : 0;
    if (o->kind == O_LINE_ || o->kind == O_CURVE)
    {
        half += o->look.arrow ? 10 + 3 * o->look.width : 0;
    }
    *x0 = (o->x0 < o->x1 ? o->x0 : o->x1) - half;
    *x1 = (o->x0 < o->x1 ? o->x1 : o->x0) + half;
    *y0 = (o->y0 < o->y1 ? o->y0 : o->y1) - half;
    *y1 = (o->y0 < o->y1 ? o->y1 : o->y0) + half;
}

int chosen_bounds(DRAWING *d, int *x0, int *y0, int *x1, int *y1)
{
    int i, any = 0;
    for (i = 0; i < d->n; i++)
    {
        OBJ *o = d->o[i];
        int a = o->x0 < o->x1 ? o->x0 : o->x1, b = o->x0 < o->x1 ? o->x1 : o->x0, c = o->y0 < o->y1 ? o->y0 : o->y1, e = o->y0 < o->y1 ? o->y1 : o->y0;
        if (!o->chosen)
        {
            continue;
        }
        *x0 = !any || a < *x0 ? a : *x0;
        *x1 = !any || b > *x1 ? b : *x1;
        *y0 = !any || c < *y0 ? c : *y0;
        *y1 = !any || e > *y1 ? e : *y1;
        any = 1;
    }
    return any;
}

/* ---- choosing ---- */

void choose_all(DRAWING *d, int on)
{
    int i;
    for (i = 0; i < d->n; i++)
    {
        d->o[i]->chosen = on;
    }
}

void choose(DRAWING *d, OBJ *o, int on)
{
    int i;
    o->chosen = on;
    for (i = 0; o->group && i < d->n; i++)
    {
        if (d->o[i]->group == o->group)
        {
            d->o[i]->chosen = on;
        }
    }
}

int nchosen(DRAWING *d)
{
    int i, n = 0;
    for (i = 0; i < d->n; i++)
    {
        n += d->o[i]->chosen;
    }
    return n;
}

/* ---- changing ---- */

void move_by(OBJ *o, int dx, int dy)
{
    int i;
    o->x0 += dx;
    o->x1 += dx;
    o->y0 += dy;
    o->y1 += dy;
    for (i = 0; i < o->n; i++)
    {
        o->p[2 * i] += dx;
        o->p[2 * i + 1] += dy;
    }
}

static int scaled(int v, int from0, int from1, int to0, int to1)
{
    long w = from1 - from0;
    if (!w)
    {
        return to0 + v - from0;
    }
    return to0 + (int)(((long)(v - from0) * (to1 - to0) + (((v - from0) < 0) == ((to1 - to0) < 0) ? w / 2 : -w / 2)) / w);
}

void fit_into(OBJ *o, int x0, int y0, int x1, int y1, int a0, int b0, int a1, int b1)
{
    int i, was = o->y1 - o->y0, now;
    o->x0 = scaled(o->x0, x0, x1, a0, a1);
    o->x1 = scaled(o->x1, x0, x1, a0, a1);
    o->y0 = scaled(o->y0, y0, y1, b0, b1);
    o->y1 = scaled(o->y1, y0, y1, b0, b1);
    for (i = 0; i < o->n; i++)
    {
        o->p[2 * i] = scaled(o->p[2 * i], x0, x1, a0, a1);
        o->p[2 * i + 1] = scaled(o->p[2 * i + 1], y0, y1, b0, b1);
    }
    if (o->kind != O_LINE_)
    {
        if (o->x0 > o->x1)
        {
            i = o->x0;
            o->x0 = o->x1;
            o->x1 = i;
        }
        if (o->y0 > o->y1)
        {
            i = o->y0;
            o->y0 = o->y1;
            o->y1 = i;
        }
    }
    if (o->kind == O_TEXT_ && was)              /* letters keep their shape: the height counts */
    {
        now = (int)((long)o->look.size * (o->y1 - o->y0) / was);
        o->look.size = now < 4 ? 4 : now > 288 ? 288 : now;
        obj_box(o);
    }
}

void delete_chosen(DRAWING *d)
{
    int i, k;
    for (i = k = 0; i < d->n; i++)
    {
        if (d->o[i]->chosen)
        {
            obj_free(d->o[i]);
        }
        else
        {
            d->o[k++] = d->o[i];
        }
    }
    d->n = k;
}

void order_chosen(DRAWING *d, int front)
{
    OBJ **q = malloc((d->n + 1) * sizeof *q);
    int i, k = 0, pass;
    if (!q)
    {
        return;
    }
    for (pass = 0; pass < 2; pass++)
    {
        for (i = 0; i < d->n; i++)
        {
            if ((d->o[i]->chosen != 0) == (pass == front))
            {
                q[k++] = d->o[i];
            }
        }
    }
    memcpy(d->o, q, d->n * sizeof *q);
    free(q);
}

void group_chosen(DRAWING *d, int on)
{
    int i;
    d->groups++;
    for (i = 0; i < d->n; i++)
    {
        if (d->o[i]->chosen)
        {
            d->o[i]->group = on ? d->groups : 0;
        }
    }
}

/* each group stays together */
void align_chosen(DRAWING *d, int how)
{
    int x0, y0, x1, y1, i, k;
    if (!chosen_bounds(d, &x0, &y0, &x1, &y1))
    {
        return;
    }
    for (i = 0; i < d->n; i++)
    {
        OBJ *o = d->o[i];
        int a0, b0, a1, b1, dx = 0, dy = 0, first = 1, l, r, t, b;
        if (!o->chosen)
        {
            continue;
        }
        for (k = 0; k < i && o->group; k++)
        {
            if (d->o[k]->group == o->group)
            {
                break;
            }
        }
        if (o->group && k < i)
        {
            continue;                           /* its group has been moved already */
        }
        for (k = i; k < d->n; k++)
        {
            OBJ *q = d->o[k];
            if (q != o && (!o->group || q->group != o->group))
            {
                continue;
            }
            l = q->x0 < q->x1 ? q->x0 : q->x1;
            r = q->x0 < q->x1 ? q->x1 : q->x0;
            t = q->y0 < q->y1 ? q->y0 : q->y1;
            b = q->y0 < q->y1 ? q->y1 : q->y0;
            a0 = first || l < a0 ? l : a0;
            a1 = first || r > a1 ? r : a1;
            b0 = first || t < b0 ? t : b0;
            b1 = first || b > b1 ? b : b1;
            first = 0;
        }
        switch (how)
        {
            case 0: dx = x0 - a0; break;
            case 1: dx = (x0 + x1 - a0 - a1) / 2; break;
            case 2: dx = x1 - a1; break;
            case 3: dy = y0 - b0; break;
            case 4: dy = (y0 + y1 - b0 - b1) / 2; break;
            case 5: dy = y1 - b1; break;
        }
        for (k = i; k < d->n; k++)
        {
            if (d->o[k] == o || (o->group && d->o[k]->group == o->group))
            {
                move_by(d->o[k], dx, dy);
            }
        }
    }
}

void turn_chosen(DRAWING *d, int how)
{
    int x0, y0, x1, y1, i, k, cx, cy;
    if (!chosen_bounds(d, &x0, &y0, &x1, &y1))
    {
        return;
    }
    cx = (x0 + x1) / 2;
    cy = (y0 + y1) / 2;
    for (i = 0; i < d->n; i++)
    {
        OBJ *o = d->o[i];
        int a, b, w = o->x1 - o->x0, h = o->y1 - o->y0;
        if (!o->chosen)
        {
            continue;
        }
#define PLACE(x, y) (a = (x) - cx, b = (y) - cy, (x) = cx + (how == 0 ? -b : how == 1 ? -a : a), (y) = cy + (how == 0 ? a : how == 1 ? b : -b))
        if (o->kind == O_TEXT_ || o->kind == O_PICTURE)     /* these stay upright, but go to their new place */
        {
            int mx = o->x0 + w / 2, my = o->y0 + h / 2;
            PLACE(mx, my);
            move_by(o, mx - w / 2 - o->x0, my - h / 2 - o->y0);
            continue;
        }
        for (k = 0; k < o->n; k++)
        {
            PLACE(o->p[2 * k], o->p[2 * k + 1]);
        }
        PLACE(o->x0, o->y0);
        PLACE(o->x1, o->y1);
        if (o->kind != O_LINE_)
        {
            if (o->x0 > o->x1)
            {
                a = o->x0;
                o->x0 = o->x1;
                o->x1 = a;
            }
            if (o->y0 > o->y1)
            {
                a = o->y0;
                o->y0 = o->y1;
                o->y1 = a;
            }
        }
    }
}
