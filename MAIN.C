/* FDraw: the windows, the mouse, the menus.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FDRAW.H"
#include <contact.h>

enum { T_SELECT, T_LINE, T_BOX, T_ROUND, T_OVAL, T_POLY, T_FREE, T_TEXT };
int tool;
static OBJ *building;                           /* a polygon that gets more corners with each click */
static FORM *building_in;
extern int handle_at(DRAWING *d, long x, long y);

FORM *page_top(void)
{
    FORM *f = doc_top();
    return f ? f : doc_next(NULL);
}

/* ---- Undo ---- the whole drawing as a text: simple, and never wrong */

static void push(char **list, int *n, char *t)
{
    if (!t)
    {
        return;
    }
    if (*n == 12)
    {
        free(list[0]);
        memmove(list, list + 1, 11 * sizeof *list);
        --*n;
    }
    list[(*n)++] = t;
}

static void forget(char **list, int *n)
{
    while (*n)
    {
        free(list[--*n]);
    }
}

void remember(FORM *f)
{
    DRAWING *d = D_OF(f);
    long size;
    push(d->undo, &d->nundo, as_text(d, 0, &size));
    forget(d->redo, &d->nredo);
}

void after(FORM *f)
{
    doc_changed(f);
    form_redraw(f);
    tools_show();
}

void back(FORM *f, int redo)
{
    DRAWING *d = D_OF(f);
    long size;
    char *t;
    if (redo ? !d->nredo : !d->nundo)
    {
        return;
    }
    t = redo ? d->redo[--d->nredo] : d->undo[--d->nundo];
    if (redo)
    {
        push(d->undo, &d->nundo, as_text(d, 0, &size));
    }
    else
    {
        push(d->redo, &d->nredo, as_text(d, 0, &size));
    }
    building = NULL;
    from_text(d, t, 0);
    free(t);
    size_page(f);
    after(f);
}

/* ---- the document ---- */

void page_open(FORM *f, CONTROL *c)
{
    static int first = 1, n;
    DRAWING *d = calloc(1, sizeof *d);
    GRECT r;
    int w = 136 * app_cw / 8 + 6;                /* beside the tools */
    (void)c;
    if (!d)
    {
        doc_error(f, "There is not enough memory.");
        return;
    }
    d->w = setting_number("paper.w", 2100);
    d->h = setting_number("paper.h", 2970);
    d->grid = setting_number("grid", 50);
    d->zoom = 100;
    f->data = d;
    size_page(f);
    doc_step(f, 16, 16);
    wind_rect(0, WF_WORKXYWH, &r);
    w = setting_number("tools", 1) ? w : 0;
    n = r.w < 500 ? 0 : n;                      /* ST low: no room to put them one below the other */
    form_place(f, r.x + w + n % 4 * 2 * app_cw, r.y + n % 4 * app_ch, r.w - w - n % 4 * 2 * app_cw, r.h - n % 4 * app_ch);
    n++;
    if (first)
    {
        first = 0;
        if (setting_number("tools", 1))
        {
            m_tools(NULL, NULL);
        }
        port_open();
    }
}

void page_close(FORM *f, CONTROL *c)
{
    DRAWING *d = D_OF(f);
    (void)c;
    if (d)
    {
        if (building_in == f)
        {
            building = NULL;
        }
        drawing_empty(d);
        forget(d->undo, &d->nundo);
        forget(d->redo, &d->nredo);
        free(d->o);
        free(d);
        f->data = NULL;
    }
}

void page_load(FORM *f, CONTROL *c)
{
    DRAWING *d = D_OF(f);
    const char *p = doc_path(f), *e = strrchr(p, '.');
    char *t;
    int ok = 0;
    (void)c;
    if (e && !stricmp(e, ".GEM"))
    {
        META *m = meta_load(p);
        ok = m && from_meta(d, m, 100, 100);
        meta_free(m);
        choose_all(d, 0);
    }
    else
    {
        t = file_read(p, NULL);
        ok = t && from_text(d, t, 0);
        free(t);
    }
    if (!ok)
    {
        doc_error(f, "It is not a drawing that FDraw knows.");
        return;
    }
    choose_all(d, 0);
    size_page(f);
}

void page_save(FORM *f, CONTROL *c)
{
    const char *p = doc_path(f), *e = strrchr(p, '.');
    long size;
    char *t;
    int ok;
    (void)c;
    if (e && (!stricmp(e, ".GEM") || !stricmp(e, ".PDF")))
    {
        ok = export_to(D_OF(f), p);
    }
    else
    {
        t = as_text(D_OF(f), 0, &size);
        ok = t && file_write(p, t, size);
        free(t);
    }
    if (!ok)
    {
        doc_error(f, "Is the disk full or write-protected?");
    }
}

/* ---- the mouse ---- */

/* from a place in the document to one on the screen */
static void screen(FORM *f, GRECT *r, int *dx, int *dy)
{
    long x, y;
    int w, h;
    doc_area(f, &x, &y, &w, &h);
    wind_rect(f->win, WF_WORKXYWH, r);
    r->y += r->h - h;
    r->h = h;
    r->w = w;
    *dx = r->x - (int)x;
    *dy = r->y - (int)y;
}

/* an outline that goes away when it is drawn again */
static void ghost(FORM *f, int kind, int x0, int y0, int x1, int y1)
{
    GRECT r;
    int dx, dy;
    short p[10];
    screen(f, &r, &dx, &dy);
    x0 += dx;
    x1 += dx;
    y0 += dy;
    y1 += dy;
    graf_mouse(M_OFF, NULL);
    vs_clip(app_vdi, 1, &r);
    vswr_mode(app_vdi, 3);
    vsl_color(app_vdi, 1);
    vsl_width(app_vdi, 1);
    vsl_type(app_vdi, 1);
    if (kind == O_LINE_)
    {
        p[0] = x0;
        p[1] = y0;
        p[2] = x1;
        p[3] = y1;
        v_pline(app_vdi, 2, p);
    }
    else if (kind == O_OVAL)
    {
        v_ellarc(app_vdi, (x0 + x1) / 2, (y0 + y1) / 2, abs(x1 - x0) / 2, abs(y1 - y0) / 2, 0, 3600);
    }
    else
    {
        p[0] = p[6] = p[8] = x0;
        p[1] = p[3] = p[9] = y0;
        p[2] = p[4] = x1;
        p[5] = p[7] = y1;
        v_pline(app_vdi, 5, p);
    }
    vswr_mode(app_vdi, 1);
    vs_clip(app_vdi, 0, &r);
    graf_mouse(M_ON, NULL);
}

/* drags an outline from a place. In units; 0: the mouse was not moved */
static int drag_box(FORM *f, int kind, int *x0, int *y0, int *x1, int *y1, int raw)
{
    DRAWING *d = D_OF(f);
    int a, b, shown = 0, px = 0, py = 0, fx = to_dots(d, *x0), fy = to_dots(d, *y0);
    *x1 = *x0;
    *y1 = *y0;
    wind_update(BEG_MCTRL);
    while (form_drag(f))
    {
        a = to_units(d, f->x);
        b = to_units(d, f->y);
        if (!raw)
        {
            a = snapped(d, a);
            b = snapped(d, b);
        }
        if (_form_shift & 3 && kind != 0)       /* Shift: straight lines, squares and circles */
        {
            int w = abs(a - *x0), h = abs(b - *y0);
            if (kind == O_LINE_ && w > 2 * h)
            {
                b = *y0;
            }
            else if (kind == O_LINE_ && h > 2 * w)
            {
                a = *x0;
            }
            else
            {
                w = w > h ? w : h;
                a = *x0 + (a < *x0 ? -w : w);
                b = *y0 + (b < *y0 ? -w : w);
            }
        }
        if (a == *x1 && b == *y1)
        {
            continue;
        }
        if (shown)
        {
            ghost(f, kind, fx, fy, px, py);
        }
        *x1 = a;
        *y1 = b;
        px = to_dots(d, a);
        py = to_dots(d, b);
        ghost(f, kind, fx, fy, px, py);
        shown = 1;
    }
    if (shown)
    {
        ghost(f, kind, fx, fy, px, py);
    }
    wind_update(END_MCTRL);
    return shown && (*x0 != *x1 || *y0 != *y1);
}

static void sort2(int *a, int *b)
{
    int t = *a;
    if (*a > *b)
    {
        *a = *b;
        *b = t;
    }
}

/* the chosen ones follow the mouse, or are pulled at one of the eight handles */
static void drag_chosen(FORM *f, int handle)
{
    DRAWING *d = D_OF(f);
    int x0, y0, x1, y1, a0, b0, a1, b1, sx = to_units(d, f->x), sy = to_units(d, f->y), shown = 0, i;
    if (!chosen_bounds(d, &x0, &y0, &x1, &y1))
    {
        return;
    }
    a0 = x0;
    b0 = y0;
    a1 = x1;
    b1 = y1;
    wind_update(BEG_MCTRL);
    while (form_drag(f))
    {
        int dx = to_units(d, f->x) - sx, dy = to_units(d, f->y) - sy, n0 = x0, m0 = y0, n1 = x1, m1 = y1;
        if (handle < 0)
        {
            if (!shown && abs(to_dots(d, dx)) < 3 && abs(to_dots(d, dy)) < 3)
            {
                continue;
            }
            dx = snapped(d, x0 + dx) - x0;
            dy = snapped(d, y0 + dy) - y0;
            n0 += dx;
            n1 += dx;
            m0 += dy;
            m1 += dy;
        }
        else
        {
            if (handle == 0 || handle == 7 || handle == 6)
            {
                n0 = snapped(d, x0 + dx);
            }
            if (handle >= 2 && handle <= 4)
            {
                n1 = snapped(d, x1 + dx);
            }
            if (handle <= 2)
            {
                m0 = snapped(d, y0 + dy);
            }
            if (handle >= 4 && handle <= 6)
            {
                m1 = snapped(d, y1 + dy);
            }
            if (_form_shift & 3 && !(handle & 1) && x1 > x0 && y1 > y0)         /* Shift keeps the shape */
            {
                int h = (int)((long)(n1 - n0) * (y1 - y0) / (x1 - x0));
                if (handle <= 2)
                {
                    m0 = m1 - h;
                }
                else
                {
                    m1 = m0 + h;
                }
            }
        }
        if (n0 == a0 && n1 == a1 && m0 == b0 && m1 == b1)
        {
            continue;
        }
        if (shown)
        {
            ghost(f, O_BOX, to_dots(d, a0), to_dots(d, b0), to_dots(d, a1), to_dots(d, b1));
        }
        a0 = n0;
        a1 = n1;
        b0 = m0;
        b1 = m1;
        ghost(f, O_BOX, to_dots(d, a0), to_dots(d, b0), to_dots(d, a1), to_dots(d, b1));
        shown = 1;
    }
    if (shown)
    {
        ghost(f, O_BOX, to_dots(d, a0), to_dots(d, b0), to_dots(d, a1), to_dots(d, b1));
    }
    wind_update(END_MCTRL);
    if (!shown || (a0 == x0 && b0 == y0 && a1 == x1 && b1 == y1))
    {
        return;
    }
    remember(f);
    for (i = 0; i < d->n; i++)
    {
        if (d->o[i]->chosen)
        {
            if (handle < 0)
            {
                move_by(d->o[i], a0 - x0, b0 - y0);
            }
            else
            {
                fit_into(d->o[i], x0, y0, x1, y1, a0, b0, a1, b1);
            }
        }
    }
    after(f);
}

static int ask_text(char *b)
{
    return app_ask("Text:", b, 100) && *b;
}

static OBJ *new_text(DRAWING *d, int x, int y, const char *t)
{
    OBJ *o = obj_new(d, O_TEXT_, x, y, x, y);
    if (o)
    {
        o->text = strdup(t);
        if (o->look.line < 0)
        {
            o->look.line = BLACK;
        }
        obj_box(o);
    }
    return o;
}

/* what is being built is ready */
static void built(FORM *f)
{
    DRAWING *d = D_OF(f);
    if (building && building_in == f)
    {
        if (building->n < 2)
        {
            building->chosen = 1;
            delete_chosen(d);
        }
        else
        {
            choose_all(d, 0);
            building->chosen = 1;
        }
        building = NULL;
        after(f);
    }
}

static void select_click(FORM *f, int x, int y)
{
    DRAWING *d = D_OF(f);
    int h = handle_at(d, f->x, f->y), x1, y1, i;
    OBJ *o = h < 0 ? obj_at(d, x, y) : NULL;
    if (h >= 0)
    {
        drag_chosen(f, h);
        return;
    }
    if (!o)
    {
        if (!(_form_shift & 3))
        {
            choose_all(d, 0);
        }
        form_redraw(f);
        if (drag_box(f, 0, &x, &y, &x1, &y1, 1))
        {
            sort2(&x, &x1);
            sort2(&y, &y1);
            for (i = 0; i < d->n; i++)
            {
                int a0, b0, a1, b1;
                bounds(d->o[i], &a0, &b0, &a1, &b1);
                if (a0 >= x && a1 <= x1 && b0 >= y && b1 <= y1)
                {
                    choose(d, d->o[i], 1);
                }
            }
        }
        form_redraw(f);
        tools_show();
        return;
    }
    if (f->clicks > 1 && o->kind == O_TEXT_)
    {
        m_text(f, NULL);
        return;
    }
    if (_form_shift & 3)
    {
        choose(d, o, !o->chosen);
        form_redraw(f);
        tools_show();
        return;
    }
    if (!o->chosen)
    {
        choose_all(d, 0);
        choose(d, o, 1);
        form_redraw(f);
        tools_show();
    }
    drag_chosen(f, -1);
}

void page_click(FORM *f, CONTROL *c)
{
    static const char kinds[] = { 0, O_LINE_, O_BOX, O_ROUND, O_OVAL };
    DRAWING *d = D_OF(f);
    int x = to_units(d, f->x), y = to_units(d, f->y), sx = snapped(d, x), sy = snapped(d, y), x1, y1;
    OBJ *o;
    char b[104] = "";
    (void)c;
    if (tool != T_POLY)
    {
        built(f);
    }
    switch (tool)
    {
        case T_SELECT:
            select_click(f, x, y);
            return;
        case T_TEXT:
            if (ask_text(b))
            {
                remember(f);
                choose_all(d, 0);
                o = new_text(d, sx, sy, b);
                if (o)
                {
                    o->chosen = 1;
                }
                after(f);
            }
            return;
        case T_POLY:
            if (building && building_in != f)
            {
                built(building_in);
            }
            if (building && f->clicks > 1)
            {
                built(f);
                return;
            }
            if (!building)
            {
                short p[2];
                remember(f);
                choose_all(d, 0);
                building = obj_new(d, O_POLY, sx, sy, sx, sy);
                building_in = f;
                p[0] = sx;
                p[1] = sy;
                if (building)
                {
                    obj_points(building, p, 1);
                }
                return;
            }
            if (building->n < 120)
            {
                short p[250];
                memcpy(p, building->p, building->n * 4);
                p[2 * building->n] = sx;
                p[2 * building->n + 1] = sy;
                obj_points(building, p, building->n + 1);
                form_redraw(f);
            }
            return;
        case T_FREE:
        {
            static short p[250];
            int n = 1, lx = to_dots(d, x), ly = to_dots(d, y);
            p[0] = x;
            p[1] = y;
            wind_update(BEG_MCTRL);
            while (form_drag(f) && n < 120)
            {
                int nx = (int)f->x, ny = (int)f->y;
                if (abs(nx - lx) + abs(ny - ly) < 4)
                {
                    continue;
                }
                ghost(f, O_LINE_, lx, ly, nx, ny);
                if (n > 1)                      /* straight on? then the point before is not needed */
                {
                    long ax = p[2 * n - 2] - p[2 * n - 4], ay = p[2 * n - 1] - p[2 * n - 3], bx = to_units(d, nx) - p[2 * n - 2], by = to_units(d, ny) - p[2 * n - 1];
                    if (labs(ax * by - ay * bx) * 8 < ax * bx + ay * by)
                    {
                        n--;
                    }
                }
                p[2 * n] = to_units(d, nx);
                p[2 * n + 1] = to_units(d, ny);
                n++;
                lx = nx;
                ly = ny;
            }
            wind_update(END_MCTRL);
            if (n > 1)
            {
                remember(f);
                choose_all(d, 0);
                o = obj_new(d, O_CURVE, x, y, x, y);
                if (o)
                {
                    obj_points(o, p, n);
                    o->chosen = 1;
                }
                after(f);
            }
            return;
        }
    }
    if (!drag_box(f, kinds[tool], &sx, &sy, &x1, &y1, 0))
    {
        o = obj_at(d, x, y);                    /* only a click: it chooses */
        choose_all(d, 0);
        if (o)
        {
            choose(d, o, 1);
        }
        form_redraw(f);
        tools_show();
        return;
    }
    if (tool != T_LINE)
    {
        sort2(&sx, &x1);
        sort2(&sy, &y1);
    }
    remember(f);
    choose_all(d, 0);
    o = obj_new(d, kinds[tool], sx, sy, x1, y1);
    if (o)
    {
        o->chosen = 1;
    }
    after(f);
}

void page_key(FORM *f, CONTROL *c)
{
    DRAWING *d = D_OF(f);
    int k = f->keycode & 255, scan = f->keycode >> 8 & 255, dx, dy, i, step = _form_shift & 3 ? 1 : snap ? d->grid : 10;
    (void)c;
    if (k == 13 || k == 27)
    {
        if (building)
        {
            built(f);
        }
        else if (k == 27)
        {
            choose_all(d, 0);
            form_redraw(f);
        }
        f->keycode = 0;
        return;
    }
    if (k == 127 || k == 8)
    {
        m_delete(f, NULL);
        f->keycode = 0;
        return;
    }
    if (scan == 0x61)
    {
        m_undo(f, NULL);
        f->keycode = 0;
        return;
    }
    dx = scan == 0x4b ? -step : scan == 0x4d ? step : 0;
    dy = scan == 0x48 ? -step : scan == 0x50 ? step : 0;
    if ((dx || dy) && nchosen(d))               /* the arrows move what is chosen; without a choice they scroll */
    {
        remember(f);
        for (i = 0; i < d->n; i++)
        {
            if (d->o[i]->chosen)
            {
                move_by(d->o[i], dx, dy);
            }
        }
        after(f);
        f->keycode = 0;
    }
}

/* ---- the tools ---- */

static const short widths[] = { 1, 3, 5, 10, 20, 40 };

/* the window shows the look of the first thing that is chosen, or that for new ones */
void tools_show(void)
{
    FORM *f = page_top();
    DRAWING *d = f ? D_OF(f) : NULL;
    int i;
    for (i = 0; d && i < d->n; i++)
    {
        if (d->o[i]->chosen)
        {
            look = d->o[i]->look;
            break;
        }
    }
    if (!frm_tools.win)
    {
        return;
    }
    for (i = 0; i < 5 && widths[i] < look.width; i++)
    {
    }
    ctl_set(&tools_width, i);
    ctl_set(&tools_pattern, look.pattern);
    ctl_set(&tools_dash, look.dash);
    ctl_set(&tools_arrow, look.arrow);
    ctl_set(&tools_size, look.size);
    ctl_set(&tools_bold, (look.style & BOLD) != 0);
    ctl_set(&tools_italic, (look.style & ITALIC) != 0);
    ctl_redraw(&tools_lines);
    ctl_redraw(&tools_fills);
}

/* what is chosen gets the new look; which: only this part of it */
enum { L_LINE = 1, L_FILL = 2, L_PATTERN = 4, L_WIDTH = 8, L_DASH = 16, L_ARROW = 32, L_SIZE = 64, L_STYLE = 128 };
static void apply(int which)
{
    FORM *f = page_top();
    DRAWING *d = f ? D_OF(f) : NULL;
    LOOK l = look;
    int i;
    if (!d || !nchosen(d))
    {
        return;
    }
    remember(f);
    for (i = 0; i < d->n; i++)
    {
        OBJ *o = d->o[i];
        if (!o->chosen)
        {
            continue;
        }
        o->look.line = which & L_LINE ? l.line : o->look.line;
        o->look.fill = which & L_FILL ? l.fill : o->look.fill;
        o->look.pattern = which & L_PATTERN ? l.pattern : o->look.pattern;
        o->look.width = which & L_WIDTH ? l.width : o->look.width;
        o->look.dash = which & L_DASH ? l.dash : o->look.dash;
        o->look.arrow = which & L_ARROW ? l.arrow : o->look.arrow;
        o->look.style = which & L_STYLE ? l.style : o->look.style;
        if (which & L_SIZE && o->kind == O_TEXT_)
        {
            o->look.size = l.size;
            obj_box(o);
        }
    }
    after(f);
}

void on_tool(FORM *f, CONTROL *c)
{
    (void)f;
    if (building)
    {
        built(building_in);
    }
    tool = ctl_value(c);
}

/* 16 colours in two rows, and none */
void colours_draw(FORM *f, CONTROL *c)
{
    GRECT r;
    int i, w, h, now = c == &tools_lines ? look.line : look.fill;
    (void)f;
    ctl_rect(c, &r);
    w = r.w / 9;
    h = r.h / 2;
    for (i = -1; i < 16; i++)
    {
        int x = i < 0 ? 0 : (i % 8 + 1) * w, y = i < 0 ? 0 : i / 8 * h, k = i < 0 ? r.h : h;
        draw_color(i < 0 ? WHITE : i);
        draw_box(x + 1, y + 1, w - 2, k - 2);
        draw_color(BLACK);
        if (i < 0)
        {
            draw_line(x + 1, y + 1, x + w - 2, y + k - 2);
            draw_line(x + 1, y + k - 2, x + w - 2, y + 1);
        }
        if (i == now)
        {
            draw_frame(x, y, w, k);
            draw_frame(x + 1, y + 1, w - 2, k - 2);
        }
    }
}

void colours_click(FORM *f, CONTROL *c)
{
    GRECT r;
    int i;
    ctl_rect(c, &r);
    i = (int)(f->x / (r.w / 9)) - 1 + (int)(f->y / (r.h / 2)) * 8;
    i = f->x < r.w / 9 ? -1 : i > 15 ? 15 : i;
    if (c == &tools_lines)
    {
        look.line = i;
        apply(L_LINE);
    }
    else
    {
        look.fill = i;
        apply(L_FILL);
    }
    ctl_redraw(c);
}

void on_look(FORM *f, CONTROL *c)
{
    int which = c == &tools_width ? L_WIDTH : c == &tools_pattern ? L_PATTERN : c == &tools_dash ? L_DASH : c == &tools_arrow ? L_ARROW : c == &tools_size ? L_SIZE : L_STYLE;
    (void)f;
    look.width = widths[ctl_value(&tools_width) < 0 ? 1 : ctl_value(&tools_width)];
    look.pattern = ctl_value(&tools_pattern) < 0 ? 0 : ctl_value(&tools_pattern);
    look.dash = ctl_value(&tools_dash) < 0 ? 0 : ctl_value(&tools_dash);
    look.arrow = ctl_value(&tools_arrow) < 0 ? 0 : ctl_value(&tools_arrow);
    look.size = ctl_value(&tools_size);
    look.style = (ctl_value(&tools_bold) ? BOLD : 0) | (ctl_value(&tools_italic) ? ITALIC : 0);
    apply(which);
}

void on_tools_done(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    menu_check(&menu_m_tools, 0);
    set_setting_number("tools", 0);
}

void m_tools(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (frm_tools.win)
    {
        form_close(&frm_tools);
        return;
    }
    if (!setting_text("window tools", NULL))
    {
        GRECT r;
        wind_rect(0, WF_WORKXYWH, &r);
        form_place(&frm_tools, r.x, r.y, 0, 0);
    }
    if (form_show(&frm_tools))
    {
        toolbar_press(&tools_what, tool, 1);
        tools_show();
        menu_check(&menu_m_tools, 1);
        set_setting_number("tools", 1);
    }
}

/* ---- the menus ---- */

#define PAGE FORM *p = page_top(); DRAWING *d = p ? D_OF(p) : NULL; (void)f; (void)c; if (!d) return; if (building) built(building_in)
#define CHOSEN PAGE; if (!nchosen(d)) return

void m_undo(FORM *f, CONTROL *c)
{
    PAGE;
    back(p, 0);
}

void m_redo(FORM *f, CONTROL *c)
{
    PAGE;
    back(p, 1);
}

static void copy(DRAWING *d)
{
    long size;
    char *t, b[150];
    int i;
    if (!clip_clear())
    {
        app_say("There is no clipboard.");
        return;
    }
    t = as_text(d, 1, &size);
    if (t)
    {
        clip_put("FDR", t, size);
        free(t);
    }
    to_meta(d, clip_path("GEM", b), 1);
    for (i = 0; i < d->n; i++)                  /* a text alone is a text for others too */
    {
        if (d->o[i]->chosen && d->o[i]->kind == O_TEXT_ && nchosen(d) == 1)
        {
            clip_put("TXT", d->o[i]->text, strlen(d->o[i]->text));
        }
    }
}

void m_copy(FORM *f, CONTROL *c)
{
    CHOSEN;
    copy(d);
}

void m_cut(FORM *f, CONTROL *c)
{
    CHOSEN;
    copy(d);
    remember(p);
    delete_chosen(d);
    after(p);
}

/* the middle of what the window shows */
static void middle(FORM *p, int *x, int *y)
{
    DRAWING *d = D_OF(p);
    long ax, ay;
    int w, h;
    doc_area(p, &ax, &ay, &w, &h);
    *x = to_units(d, ax + w / 4);
    *y = to_units(d, ay + h / 4);
}

/* a text for each line; t is changed for a moment */
static void put_text(FORM *p, char *t)
{
    DRAWING *d = D_OF(p);
    char *l = t;
    int x, y, i;
    middle(p, &x, &y);
    remember(p);
    choose_all(d, 0);
    for (i = 0; *l && i < 30; i++)
    {
        int n = strcspn(l, "\r\n");
        OBJ *o;
        char was = l[n > 100 ? 100 : n];
        l[n > 100 ? 100 : n] = 0;
        if (n && (o = new_text(d, snapped(d, x), snapped(d, y) + i * look.size * 4, l)) != NULL)
        {
            o->chosen = 1;
        }
        l[n > 100 ? 100 : n] = was;
        l += n;
        l += *l == '\r';
        l += *l == '\n';
    }
}

void m_paste(FORM *f, CONTROL *c)
{
    char *t, b[150], q[140];
    META *m;
    int x, y, i;
    PAGE;
    middle(p, &x, &y);
    if ((t = clip_get("FDR", NULL)) != NULL)
    {
        remember(p);
        choose_all(d, 0);
        from_text(d, t, 1);
        for (i = 0; i < d->n; i++)              /* a little beside the first one */
        {
            if (d->o[i]->chosen)
            {
                move_by(d->o[i], d->grid, d->grid);
            }
        }
        free(t);
    }
    else if (clip_has("GEM") && (m = meta_load(clip_path("GEM", b))) != NULL)
    {
        remember(p);
        choose_all(d, 0);
        from_meta(d, m, snapped(d, x), snapped(d, y));
        meta_free(m);
    }
    else if (clip_has("IMG"))                   /* a picture stays a file of its own */
    {
        *q = 0;
        if (!file_pick(q, "Where shall the picture be kept?", "*.IMG") || !*file_name(q) || !file_copy(clip_path("IMG", b), q))
        {
            return;
        }
        bring_in(p, q);
        return;
    }
    else if ((t = clip_get("TXT", NULL)) != NULL)
    {
        put_text(p, t);
        free(t);
    }
    else
    {
        return;
    }
    after(p);
}

/* one from FContact */
void m_address(FORM *f, CONTROL *c)
{
    char *t;
    PAGE;
    t = contact_address();
    if (t)
    {
        put_text(p, t);
        free(t);
        after(p);
    }
}

void m_twice(FORM *f, CONTROL *c)
{
    long size;
    char *t;
    int i;
    CHOSEN;
    t = as_text(d, 1, &size);
    if (t)
    {
        remember(p);
        choose_all(d, 0);
        from_text(d, t, 1);
        for (i = 0; i < d->n; i++)
        {
            if (d->o[i]->chosen)
            {
                move_by(d->o[i], d->grid, d->grid);
            }
        }
        free(t);
        after(p);
    }
}

void m_delete(FORM *f, CONTROL *c)
{
    CHOSEN;
    remember(p);
    delete_chosen(d);
    after(p);
}

void m_all(FORM *f, CONTROL *c)
{
    PAGE;
    choose_all(d, 1);
    form_redraw(p);
    tools_show();
}

void m_text(FORM *f, CONTROL *c)
{
    int i;
    char b[104];
    CHOSEN;
    for (i = 0; i < d->n; i++)
    {
        OBJ *o = d->o[i];
        if (o->chosen && o->kind == O_TEXT_)
        {
            sprintf(b, "%.100s", o->text);
            if (ask_text(b))
            {
                remember(p);
                free(o->text);
                o->text = strdup(b);
                obj_box(o);
                after(p);
            }
            return;
        }
    }
}

void m_front(FORM *f, CONTROL *c)
{
    CHOSEN;
    remember(p);
    order_chosen(d, 1);
    after(p);
}

void m_back(FORM *f, CONTROL *c)
{
    CHOSEN;
    remember(p);
    order_chosen(d, 0);
    after(p);
}

void m_group(FORM *f, CONTROL *c)
{
    CHOSEN;
    remember(p);
    group_chosen(d, 1);
    after(p);
}

void m_ungroup(FORM *f, CONTROL *c)
{
    CHOSEN;
    remember(p);
    group_chosen(d, 0);
    after(p);
}

void m_align(FORM *f, CONTROL *c)
{
    static const char *const how[] = { "Left", "Middles", "Right", "Tops", "Middle h", "Bottoms" };
    const char *t = ((MENUITEM *)c)->text;
    int i;
    CHOSEN;
    for (i = 0; i < 5 && strncmp(t, how[i], strlen(how[i])); i++)
    {
    }
    remember(p);
    align_chosen(d, i);
    after(p);
}

static void turn(int how)
{
    FORM *f = NULL;
    CONTROL *c = NULL;
    CHOSEN;
    remember(p);
    turn_chosen(d, how);
    after(p);
}

void m_turn(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    turn(0);
}

void m_mirror(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    turn(1);
}

void m_flip(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    turn(2);
}

/* ---- the view ---- */

static void zoom_to(FORM *p, int percent)
{
    DRAWING *d = D_OF(p);
    long x, y;
    int w, h, cx, cy;
    doc_area(p, &x, &y, &w, &h);
    cx = to_units(d, x);
    cy = to_units(d, y);
    d->zoom = percent;
    size_page(p);
    form_redraw(p);
    doc_show(p, to_dots(d, cx), to_dots(d, cy), w, h);
}

void m_zoom(FORM *f, CONTROL *c)
{
    const char *t = ((MENUITEM *)c)->text;
    PAGE;
    zoom_to(p, *t == 'H' ? 50 : *t == 'R' ? 100 : *t == 'T' ? 200 : 400);
}

void m_whole(FORM *f, CONTROL *c)
{
    long x, y;
    int w, h, a, b;
    PAGE;
    doc_area(p, &x, &y, &w, &h);
    a = (int)((w - 8L) * 25400 / 9 / 10 * 10 / d->w / 10 * 1);
    b = (int)((h - 8L) * 25400 / 9 / 10 * 10 / d->h / 10 * 1);
    a = a < b ? a : b;
    zoom_to(p, a < 10 ? 10 : a > 400 ? 400 : a);
}

void m_snap(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    snap = !snap;
    menu_check(&menu_m_snap, snap);
}

void m_grid(FORM *f, CONTROL *c)
{
    FORM *p;
    (void)f;
    (void)c;
    show_grid = !show_grid;
    menu_check(&menu_m_grid, show_grid);
    for (p = doc_next(NULL); p; p = doc_next(p))
    {
        form_redraw(p);
    }
}

/* ---- the paper ---- */

static const short papers[][2] = { { 148, 210 }, { 210, 297 }, { 297, 420 } };
static const short grids[] = { 10, 20, 25, 50, 100 };

void on_paper_kind(FORM *f, CONTROL *c)
{
    int i = ctl_value(&paper_kind), across = ctl_value(&paper_wide);
    (void)f;
    (void)c;
    if (i >= 0 && i < 3)
    {
        ctl_set(&paper_w, papers[i][across]);
        ctl_set(&paper_h, papers[i][!across]);
    }
}

void m_paper(FORM *f, CONTROL *c)
{
    int i, w, h;
    PAGE;
    w = d->w / 10;
    h = d->h / 10;
    for (i = 0; i < 3 && !(papers[i][0] == (w < h ? w : h) && papers[i][1] == (w < h ? h : w)); i++)
    {
    }
    ctl_set(&paper_kind, i);
    ctl_set(w > h ? &paper_wide : &paper_tall, 1);
    ctl_set(&paper_w, w);
    ctl_set(&paper_h, h);
    for (i = 0; i < 4 && grids[i] < d->grid; i++)
    {
    }
    ctl_set(&paper_grid, i);
    if (!form_modal(&frm_paper))
    {
        return;
    }
    remember(p);
    w = ctl_value(&paper_w) * 10;
    h = ctl_value(&paper_h) * 10;
    if ((ctl_value(&paper_wide) && w < h) || (!ctl_value(&paper_wide) && w > h))
    {
        i = w;
        w = h;
        h = i;
    }
    d->w = w;
    d->h = h;
    d->grid = grids[ctl_value(&paper_grid) < 0 ? 3 : ctl_value(&paper_grid)];
    set_setting_number("paper.w", w);
    set_setting_number("paper.h", h);
    set_setting_number("grid", d->grid);
    size_page(p);
    after(p);
}

/* ---- files ---- */

void m_export(FORM *f, CONTROL *c)
{
    char b[140], *e;
    PAGE;
    strcpy(b, doc_path(p));
    e = strrchr(b, '.');
    if (e && e > file_name(b))
    {
        strcpy(e, ".PDF");
    }
    if (!file_pick(b, "Write a .GEM or .PDF file", "*.*") || !*file_name(b))
    {
        return;
    }
    e = strrchr(file_name(b), '.');
    if (!e || (stricmp(e, ".GEM") && stricmp(e, ".PDF")))
    {
        app_say("The name has to end in .GEM, for programs on the Atari, or in .PDF.");
        return;
    }
    if (file_exists(b) && !app_yes("This file is there already. Replace it?"))
    {
        return;
    }
    if (!export_to(d, b))
    {
        app_say("The file can't be written.");
    }
}

/* a file that is dropped on a drawing: a picture or a GEM drawing goes into it, others are opened */
void bring_in(FORM *f, const char *path)
{
    DRAWING *d = f ? D_OF(f) : NULL;
    const char *e = strrchr(path, '.');
    int x, y, w, h;
    META *m;
    OBJ *o;
    IMAGE *im;
    if (d && e && !stricmp(e, ".GEM") && (m = meta_load(path)) != NULL)
    {
        middle(f, &x, &y);
        remember(f);
        choose_all(d, 0);
        from_meta(d, m, x, y);
        meta_free(m);
        after(f);
    }
    else if (d && e && !stricmp(e, ".IMG") && (im = image_load(path)) != NULL)
    {
        middle(f, &x, &y);
        w = image_width(im);
        h = image_height(im);
        image_free(im);
        remember(f);
        choose_all(d, 0);
        o = obj_new(d, O_PICTURE, x, y, x + (int)(w * 254L / 90), y + (int)(h * 254L / 90));
        if (o)
        {
            o->text = strdup(path);
            o->chosen = 1;
        }
        after(f);
    }
    else
    {
        doc_open(NULL, path);
    }
}

void page_drop(FORM *f, CONTROL *c)
{
    const char *s = drop_text();
    char p[140];
    (void)c;
    if (*drop_kind() == '.')
    {
        if (!strcmp(drop_kind(), ".TXT"))
        {
            clip_put("TXT", s, strlen(s));
            m_paste(f, NULL);
        }
        return;
    }
    while (*s)
    {
        int n = strcspn(s, "\n");
        if (n < 139)
        {
            sprintf(p, "%.*s", n, s);
            bring_in(f, p);
        }
        s += n;
        s += *s == '\n';
    }
}
