/* FDraw, a drawing program for the Atari: things that can be moved and changed, not dots.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#ifndef FDRAW_H
#define FDRAW_H
#include "FORMS.H"
#include <formlow.h>
#include <doc.h>
#include <draw.h>
#include <drag.h>
#include <easy.h>
#include <folder.h>
#include <image.h>
#include <meta.h>
#include <share.h>
#include <toolbar.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* All places are in tenths of a millimetre from the paper's top left corner */
enum { O_LINE_ = 'L', O_BOX = 'B', O_ROUND = 'R', O_OVAL = 'O', O_POLY = 'P', O_CURVE = 'C', O_TEXT_ = 'T', O_PICTURE = 'I' };       /* a curve is not closed */
typedef struct LOOK
{
    short line, fill;                           /* colours; -1: none */
    short pattern, width, dash, arrow;          /* 0 is full, 1 to 8; tenths of a millimetre; as draw_dash; 1 at the end, 2 at the start */
    short size, style;                          /* of texts: points, BOLD | ITALIC */
} LOOK;
typedef struct OBJ
{
    short kind, group, chosen;
    short x0, y0, x1, y1;                       /* a line goes from one to the other; for all others the box around it */
    LOOK look;
    short n;                                    /* points */
    short *p;
    char *text;                                 /* or the picture's path */
    IMAGE *image;                               /* as big as it was needed last */
} OBJ;
typedef struct DRAWING
{
    OBJ **o;
    int n, room;
    short w, h, grid;                           /* the paper, the grid */
    int zoom;                                   /* percent */
    int groups;                                 /* the last number */
    char *undo[12], *redo[12];                  /* the whole drawing, as a text */
    int nundo, nredo;
} DRAWING;
#define D_OF(f) ((DRAWING *)(f)->data)

/* OBJECTS.C */
extern LOOK look;                               /* for new ones */
OBJ  *obj_new(DRAWING *d, int kind, int x0, int y0, int x1, int y1);          /* at the front; NULL: no memory */
int   obj_points(OBJ *o, const short *p, int n);
void  obj_box(OBJ *o);                          /* from its points, or its text */
void  obj_free(OBJ *o);
void  bounds(const OBJ *o, int *x0, int *y0, int *x1, int *y1);           /* sorted, with half the line */
int   chosen_bounds(DRAWING *d, int *x0, int *y0, int *x1, int *y1);      /* 0: none are */
void  choose_all(DRAWING *d, int on);
void  choose(DRAWING *d, OBJ *o, int on);       /* and its group */
int   nchosen(DRAWING *d);
void  move_by(OBJ *o, int dx, int dy);
void  fit_into(OBJ *o, int x0, int y0, int x1, int y1, int a0, int b0, int a1, int b1);     /* from the first box to the second */
void  delete_chosen(DRAWING *d);
void  order_chosen(DRAWING *d, int front);
void  group_chosen(DRAWING *d, int on);
void  align_chosen(DRAWING *d, int how);
void  turn_chosen(DRAWING *d, int how);         /* 0 by 90 degrees, 1 mirror, 2 upside down */
void  drawing_empty(DRAWING *d);

/* FILES.C */
char *as_text(DRAWING *d, int only_chosen, long *size);
int   from_text(DRAWING *d, char *t, int add);  /* 0: it is not a drawing. add: to what is there, and chosen */
int   from_meta(DRAWING *d, META *m, int x, int y);         /* a GEM drawing becomes one group. How many parts */
int   to_meta(DRAWING *d, const char *path, int only_chosen);
int   export_to(DRAWING *d, const char *path);  /* by its ending: .GEM or .PDF */

/* PDF.C */
int   to_pdf(DRAWING *d, const char *path);

/* VIEW.C */
int   to_dots(DRAWING *d, long units);          /* on the screen, at this zoom */
int   to_units(DRAWING *d, long dots);
void  paint(OBJ *o, DRAWING *d, int scale);     /* in a Draw routine. scale 0: for the screen; else so many units are a dot, for files */
OBJ  *obj_at(DRAWING *d, int x, int y);
void  redraw_box(FORM *f, int x0, int y0, int x1, int y1);
void  size_page(FORM *f);
int   snapped(DRAWING *d, int v);
int   text_wide(const OBJ *o);                  /* in units */
extern int snap, show_grid;

/* MAIN.C */
FORM *page_top(void);
void  remember(FORM *f);                        /* before a change, for Undo */
void  after(FORM *f);                           /* after it */
void  tools_show(void);                         /* the look of what is chosen */
void  bring_in(FORM *f, const char *path);
void  back(FORM *f, int redo);
extern int tool;

/* PORT.C */
void  port_open(void);

void m_delete(FORM *f, CONTROL *c); void page_drop(FORM *f, CONTROL *c); void m_text(FORM *f, CONTROL *c); void m_undo(FORM *f, CONTROL *c);
#endif
