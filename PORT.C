/* The port for scripts, "FDRAW": what other programs can ask for, through STREX. Places are tenths of a millimetre from the top left.
 *   LINE x0 y0 x1 y1       BOX, ROUND, OVAL x0 y0 x1 y1       POLYGON x y x y ...     CURVE x y x y ...
 *   TEXT x y words         PICTURE x y path (.IMG)           DRAWING x y path (.GEM)      each tells its number
 *   LOOK LINE|FILL|PATTERN|WIDTH|DASH|ARROW|SIZE|STYLE n      for new things, and what is chosen. Colours 0 to 15, -1 for none
 *   SELECT ALL|NONE|number ...                                 LIST: number, kind and box of each thing
 *   MOVE dx dy       FIT x0 y0 x1 y1       DELETE    GROUP    UNGROUP    FRONT    BACK    ALIGN LEFT|MIDDLE|RIGHT|TOP|CENTRE|BOTTOM
 *   TURN  MIRROR  FLIP      UNDO  REDO      COPY  PASTE      PAPER width height     ZOOM percent
 *   NEW    OPEN path    SAVE [path]    EXPORT path (.GEM or .PDF)
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FDRAW.H"
#include <strex.h>

static int is(const char *a, const char *b)
{
    return !stricmp(a, b);
}

static int numbers(char **p, short *v, int most)
{
    int n = 0;
    char *q;
    while (n < most)
    {
        long x = strtol(*p, &q, 10);
        if (q == *p)
        {
            break;
        }
        v[n++] = x;
        *p = q;
        while (**p == ' ' || **p == ',')
        {
            ++*p;
        }
    }
    return n;
}

static long number_result(int n)
{
    char b[12];
    sprintf(b, "%d", n);
    strex_result(b);
    return STREX_OK;
}

static void new_later(char *a)
{
    (void)a;
    doc_new(NULL);
}

static void menu_later(char *a)
{
    if (*a == 'C')
    {
        m_copy(NULL, NULL);
    }
    else
    {
        m_paste(NULL, NULL);
    }
}

static long command(char *cmd, char *arg)
{
    static const char *const names[] = { "LINE", "BOX", "ROUND", "OVAL", "POLYGON", "CURVE", "TEXT", "PICTURE", "DRAWING" }, *const looks[] = { "LINE", "FILL", "PATTERN", "WIDTH", "DASH", "ARROW", "SIZE", "STYLE" };
    static const char kinds[] = { O_LINE_, O_BOX, O_ROUND, O_OVAL, O_POLY, O_CURVE, O_TEXT_, O_PICTURE };
    static const char *const sides[] = { "LEFT", "MIDDLE", "RIGHT", "TOP", "CENTRE", "BOTTOM" };
    static short v[256];
    FORM *f = page_top();
    DRAWING *d;
    OBJ *o;
    int i, n;
    char *b, *q;
    long size;
    if (is(cmd, "NEW"))
    {
        strex_later(new_later, "");
        return STREX_OK;
    }
    if (is(cmd, "OPEN"))
    {
        return !file_exists(arg) ? strex_fail("There is no such file.") : doc_open(NULL, arg) ? STREX_OK : strex_fail("It can't be opened.");
    }
    if (!f || !D_OF(f))
    {
        return STREX_UNKNOWN;
    }
    d = D_OF(f);
    for (i = 0; i < 9; i++)
    {
        if (!is(cmd, names[i]))
        {
            continue;
        }
        n = numbers(&arg, v, i < 4 ? 4 : i < 6 ? 254 : 2);
        if (i < 4 ? n != 4 : i < 6 ? n < 4 || n & 1 : n != 2 || !*arg)
        {
            return strex_fail("The numbers are not right.");
        }
        if (i > 6 && !file_exists(arg))
        {
            return strex_fail("There is no such file.");
        }
        remember(f);
        choose_all(d, 0);
        if (i == 8)
        {
            META *m = meta_load(arg);
            n = m ? from_meta(d, m, v[0], v[1]) : 0;
            meta_free(m);
            after(f);
            return n ? number_result(d->n) : strex_fail("This is not a GEM drawing.");
        }
        o = obj_new(d, kinds[i], v[0], v[1], i < 4 ? v[2] : v[0], i < 4 ? v[3] : v[1]);
        if (!o)
        {
            return strex_fail("There is not enough memory.");
        }
        if (i > 0 && i < 4)
        {
            fit_into(o, 0, 0, 100, 100, 0, 0, 100, 100);        /* puts the corners in order */
        }
        if (i == 4 || i == 5)
        {
            obj_points(o, v, n / 2);
        }
        if (i > 5)
        {
            o->text = strdup(arg);
            if (i == 6)
            {
                obj_box(o);
            }
            else
            {
                IMAGE *im = image_load(arg);
                o->x1 = o->x0 + (int)(image_width(im) * 254L / 90);
                o->y1 = o->y0 + (int)(image_height(im) * 254L / 90);
                image_free(im);
            }
        }
        o->chosen = 1;
        after(f);
        return number_result(d->n);
    }
    if (is(cmd, "LOOK"))
    {
        q = arg + strcspn(arg, " ");
        if (*q)
        {
            *q++ = 0;
        }
        for (i = 0; i < 8 && !is(arg, looks[i]); i++)
        {
        }
        if (i == 8 || numbers(&q, v, 1) != 1)
        {
            return strex_fail("LINE, FILL, PATTERN, WIDTH, DASH, ARROW, SIZE or STYLE and a number are expected.");
        }
        ((short *)&look)[i] = v[0];
        if (nchosen(d))
        {
            remember(f);
            for (n = 0; n < d->n; n++)
            {
                if (d->o[n]->chosen)
                {
                    ((short *)&d->o[n]->look)[i] = v[0];
                    if (d->o[n]->kind == O_TEXT_)
                    {
                        obj_box(d->o[n]);
                    }
                }
            }
            after(f);
        }
        return STREX_OK;
    }
    if (is(cmd, "SELECT"))
    {
        if (is(arg, "ALL") || is(arg, "NONE") || !*arg)
        {
            choose_all(d, is(arg, "ALL"));
        }
        else
        {
            n = numbers(&arg, v, 250);
            choose_all(d, 0);
            for (i = 0; i < n; i++)
            {
                if (v[i] < 1 || v[i] > d->n)
                {
                    return strex_fail("There is no thing with this number.");
                }
                choose(d, d->o[v[i] - 1], 1);
            }
        }
        form_redraw(f);
        tools_show();
        return number_result(nchosen(d));
    }
    if (is(cmd, "LIST"))
    {
        b = q = malloc(d->n * 50L + 1);
        if (!b)
        {
            return strex_fail("There is not enough memory.");
        }
        *b = 0;
        for (i = 0; i < d->n; i++)
        {
            o = d->o[i];
            for (n = 0; n < 7 && kinds[n] != o->kind; n++)
            {
            }
            q += sprintf(q, "%s%d %s %d %d %d %d", i ? "\n" : "", i + 1, names[n], o->x0, o->y0, o->x1, o->y1);
        }
        strex_result(b);
        free(b);
        return STREX_OK;
    }
    if (is(cmd, "SAVE"))
    {
        if (!*arg)
        {
            arg = (char *)doc_path(f);
        }
        q = as_text(d, 0, &size);
        i = *arg && q && file_write(arg, q, size);
        free(q);
        if (i)
        {
            doc_saved(f, arg);
        }
        return i ? STREX_OK : strex_fail("The file can't be written.");
    }
    if (is(cmd, "EXPORT"))
    {
        return export_to(d, arg) ? STREX_OK : strex_fail("The file can't be written.");
    }
    if (is(cmd, "UNDO") || is(cmd, "REDO"))
    {
        back(f, is(cmd, "REDO"));
        return STREX_OK;
    }
    if (is(cmd, "COPY") || is(cmd, "PASTE"))
    {
        strex_later(menu_later, cmd);
        return STREX_OK;
    }
    if (is(cmd, "PAPER"))
    {
        if (numbers(&arg, v, 2) != 2 || v[0] < 100 || v[1] < 100)
        {
            return strex_fail("A width and a height are expected.");
        }
        remember(f);
        d->w = v[0];
        d->h = v[1];
        size_page(f);
        after(f);
        return STREX_OK;
    }
    if (is(cmd, "ZOOM"))
    {
        if (numbers(&arg, v, 1) != 1 || v[0] < 10 || v[0] > 800)
        {
            return strex_fail("10 to 800 is expected.");
        }
        d->zoom = v[0];
        size_page(f);
        form_redraw(f);
        return STREX_OK;
    }
    {
        static const char *const does[] = { "MOVE", "FIT", "DELETE", "GROUP", "UNGROUP", "FRONT", "BACK", "ALIGN", "TURN", "MIRROR", "FLIP" };
        int x0, y0, x1, y1;
        for (i = 0; i < 11 && !is(cmd, does[i]); i++)
        {
        }
        if (i == 11)
        {
            return STREX_UNKNOWN;
        }
        if (!chosen_bounds(d, &x0, &y0, &x1, &y1))
        {
            return strex_fail("Nothing is chosen.");
        }
        n = i < 2 ? numbers(&arg, v, i ? 4 : 2) : 0;
        if (n != (i == 0 ? 2 : i == 1 ? 4 : 0))
        {
            return strex_fail("The numbers are not right.");
        }
        if (i == 7)
        {
            for (n = 0; n < 6 && !is(arg, sides[n]); n++)
            {
            }
            if (n == 6)
            {
                return strex_fail("LEFT, MIDDLE, RIGHT, TOP, CENTRE or BOTTOM is expected.");
            }
        }
        remember(f);
        switch (i)
        {
            case 0:
            case 1:
            {
                int k;
                for (k = 0; k < d->n; k++)
                {
                    if (d->o[k]->chosen)
                    {
                        if (i)
                        {
                            fit_into(d->o[k], x0, y0, x1, y1, v[0], v[1], v[2], v[3]);
                        }
                        else
                        {
                            move_by(d->o[k], v[0], v[1]);
                        }
                    }
                }
                break;
            }
            case 2: delete_chosen(d); break;
            case 3: group_chosen(d, 1); break;
            case 4: group_chosen(d, 0); break;
            case 5: order_chosen(d, 1); break;
            case 6: order_chosen(d, 0); break;
            case 7: align_chosen(d, n); break;
            default: turn_chosen(d, i - 8);
        }
        after(f);
    }
    return STREX_OK;
}

static void given(const char *path)
{
    bring_in(NULL, path);
}

void port_open(void)
{
    strex_open("FDRAW", command);
    share_listen(given);
}
