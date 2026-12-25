/* Debase: one record in a window. Its fields are put on the form in RECORD.FRM while the program runs.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "DEBASE.H"

enum { OWN = 5, LINE = 22, BOXED = 60 };        /* what is on the form already; the height of a field; the most letters in a box */
static FORM *form;
static TABLE *table;
static long id;                                 /* 0: a new one */
static CONTROL *box[MAXFIELDS];
static char *had[MAXFIELDS];                    /* what was in the boxes, to see what has been changed */
static struct { TABLE *t; short f; } leads[8];  /* links to this table */
static int nleads;

static CONTROL *own(const char *name)
{
    return form_control(form, name);
}

/* texts of objects have to stay; there are few different ones */
static char *kept(const char *s)
{
    static char **all;
    static int n;
    int i;
    char **q;
    for (i = 0; i < n; i++)
    {
        if (!strcmp(all[i], s))
        {
            return all[i];
        }
    }
    q = realloc(all, (n + 1) * sizeof *q);
    if (!q)
    {
        return "";
    }
    all = q;
    all[n] = strdup(s);
    return all[n] ? all[n++] : "";
}

static void say(const char *s)
{
    ctl_set_text(own("said"), s);
}

/* what a link or a choice can be, a line each */
static char *lines_for(const FIELD *f)
{
    TABLE *t = link_table(f);
    char b[LONGEST + 1], *p;
    long i, size = 2, room = 0;
    if (f->type == T_CHOICE)
    {
        p = strdup(f->extra ? f->extra : "");
        for (i = 0; p && p[i]; i++)
        {
            p[i] = p[i] == ';' ? '\n' : p[i];
        }
        return p;
    }
    if (!t || t->n > 300)                       /* too many to choose from: one types */
    {
        return strdup("");
    }
    p = NULL;
    for (i = 0; i < t->n; i++)
    {
        row_title(t, t->row[i], b);
        if (size + strlen(b) + 2 > room)
        {
            char *q = realloc(p, room = (size + strlen(b)) * 2 + 200);
            if (!q)
            {
                break;
            }
            p = q;
            p[size - 2] = 0;
        }
        sprintf(p + size - 2, "%s%s", i ? "\n" : "", b);
        size += strlen(p + size - 2);
    }
    return p ? p : strdup("");
}

static const char *in_box(int i)
{
    CONTROL *c = box[i];
    return c->type == CT_CHECK ? ctl_value(c) ? "Yes" : "" : ctl_text(c);
}

static void fill(void)
{
    char b[LONGEST + 1], t[90];
    ROW *r = id ? row_find(table, id) : NULL;
    int i, k;
    long n;
    CONTROL *rel = own("related");
    if (!r)
    {
        id = 0;
    }
    sprintf(t, r ? "%s %ld" : "%s: a new record", table->name, id);
    form_title(form, t);
    for (i = 0; i < table->nf; i++)
    {
        int type = table->f[i].type;
        *b = 0;
        if (r)
        {
            cell_show(table, r, i, b);
        }
        if (type == T_CHOICE || type == T_LINK)
        {
            char *l = lines_for(&table->f[i]);
            ctl_set_text(box[i], l ? l : "");
            free(l);
            ctl_set_edit(box[i], b);
        }
        else if (type == T_YESNO)
        {
            ctl_set(box[i], *b != 0);
        }
        else
        {
            int fits = strlen(b) <= BOXED;
            if (type != T_FORMULA)
            {
                ctl_enable(box[i], fits);       /* a longer one is changed in the list */
            }
            b[BOXED] = 0;
            ctl_set_text(box[i], b);
        }
        free(had[i]);
        had[i] = strdup(in_box(i));
    }
    table_clear(rel);
    for (k = 0; r && k < nleads; k++)
    {
        TABLE *o = leads[k].t;
        for (n = 0; n < o->n; n++)
        {
            const char *v = o->row[n]->v[leads[k].f];
            if (v && atol(v) == id && table_rows(rel) < 200)
            {
                char w[300];
                int f, len = sprintf(w, "%s\t", o->name), shown_ = 0;
                for (f = 0; f < o->nf && shown_ < 4; f++)
                {
                    if (f != leads[k].f)
                    {
                        cell_show(o, o->row[n], f, b);
                        if (*b)
                        {
                            len += sprintf(w + len, "%s%.40s", shown_ ? ", " : "", b);
                            shown_++;
                        }
                    }
                }
                table_add(rel, w, BLACK, k * 0x1000000L + o->row[n]->id);
            }
        }
    }
    ctl_redraw(rel);
    toolbar_enable(own("bar"), 4, r != NULL);
    toolbar_enable(own("bar"), 6, r && nleads);
    ctl_redraw(own("bar"));
}

/* the window for this table */
static int make(TABLE *t)
{
    static CONTROL all[OWN + 2 * MAXFIELDS];
    FORM f = frm_record;
    int i, k, wide = 0, y = 32, columns, per, h, w, n = OWN;
    char b[200];
    if (form)
    {
        form_close(form);                       /* the library frees it after the next event */
    }
    form = NULL;
    table = t;
    nleads = 0;
    strcpy(b, "=LEFT.IMG ~The one before\n=RIGHT.IMG ~The next one\n-\n=NEW.IMG ~New record\n=DELETE.IMG ~Delete it\n-\n=LINK.IMG ~Add a record that belongs to this one:");
    for (i = 0; i < ntables; i++)
    {
        for (k = 0; k < tables[i]->nf; k++)
        {
            if (nleads < 8 && link_table(&tables[i]->f[k]) == t)
            {
                leads[nleads].t = tables[i];
                leads[nleads++].f = k;
                if (strlen(b) + strlen(tables[i]->name) < sizeof b - 2)
                {
                    strcat(strcat(b, nleads > 1 ? ";" : ""), tables[i]->name);
                }
            }
        }
    }
    if (!nleads)
    {
        b[strlen(b) - 1] = 0;
    }
    memcpy(all, frm_record.ctl, OWN * sizeof(CONTROL));
    all[0].text = kept(b);
    for (i = 0; i < t->nf; i++)
    {
        k = strlen(t->f[i].name);
        wide = k > wide ? k : wide;
    }
    wide = (wide + 2) * 8;
    columns = t->nf > 12 ? 2 : 1;
    per = (t->nf + columns - 1) / columns;
    w = columns == 2 ? 640 : 480;
    for (i = 0; i < t->nf; i++)
    {
        int type = t->f[i].type, x = 16 + i / per * (w / 2 - 8), room = (columns == 2 ? w / 2 - 24 : w - 32) - wide, letters;
        CONTROL *c = &all[n];
        y = 34 + i % per * LINE;
        memset(c, 0, 2 * sizeof *c);
        sprintf(b, "%s:", t->f[i].name);
        c->type = CT_LABEL;
        c->x = x;
        c->y = y;
        c->w = wide;
        c->h = 16;
        c->text = kept(b);
        c->name = "";
        c++;
        c->type = type == T_YESNO ? CT_CHECK : type == T_CHOICE || type == T_LINK ? CT_COMBO : type == T_FORMULA ? CT_LABEL : CT_EDIT;
        letters = type == T_TEXT ? BOXED : type == T_DATE ? 10 : 16;
        c->x = x + wide;
        c->y = c->type == CT_COMBO ? y - 1 : y;
        c->w = type == T_TEXT || type == T_LINK || type == T_FORMULA ? room : type == T_CHOICE ? 176 : type == T_YESNO ? 64 : letters * 8;
        c->w = c->w > room ? room : c->w;
        c->h = c->type == CT_COMBO ? 18 : 16;
        c->max = c->type == CT_EDIT ? letters : c->type == CT_COMBO ? BOXED : 0;
        c->text = type == T_YESNO ? "Yes" : "";
        c->name = kept(t->f[i].name);
        n += 2;
    }
    y = 34 + per * LINE + 4;
    h = nleads ? 72 : 0;
    all[1].y = y;
    all[1].w = w - 32;
    if (!nleads)
    {
        all[1].flags |= CF_HIDDEN;
    }
    y += h ? h + 4 : 0;
    all[2].y = y;
    all[2].w = w - 32;
    all[3].y = all[4].y = y + 20;
    all[0].w = w;
    all[4].x = w - 112;
    f.ctl = all;
    f.n = n;
    f.w = w;
    f.h = y + 44;
    form = form_new(&f);
    if (!form)
    {
        return complain("There is not enough memory.", NULL);
    }
    for (i = 0; i < t->nf; i++)
    {
        box[i] = &form->ctl[OWN + 2 * i + 1];
    }
    return 1;
}

void record_show(TABLE *t, long n)
{
    int i;
    if (!record_store())
    {
        form_show(form);
        return;
    }
    if (!form || t != table)
    {
        if (!make(t))
        {
            app_say(why);
            return;
        }
    }
    id = n;
    form_show(form);
    fill();
    say(n ? "" : "Return saves it, and the next one can follow.");
    for (i = 0; i < t->nf; i++)
    {
        if (box[i]->type == CT_EDIT || box[i]->type == CT_COMBO)
        {
            ctl_focus(box[i]);
            break;
        }
    }
}

static int different(void)
{
    int i;
    for (i = 0; form && i < table->nf; i++)
    {
        if (table->f[i].type != T_FORMULA && !(box[i]->flags & CF_DISABLED) && had[i] && strcmp(had[i], in_box(i)))
        {
            return 1;
        }
    }
    return 0;
}

/* something else has changed the records */
void record_again(void)
{
    if (form && !different())
    {
        if (id && !row_find(table, id))
        {
            record_close();
            return;
        }
        fill();
    }
}

void record_close(void)
{
    if (form)
    {
        FORM *f = form;
        form = NULL;
        form_close(f);
    }
    table = NULL;
}

int record_store(void)
{
    char out[LONGEST + 1];
    ROW *r, *old;
    int i, fresh = !id;
    if (!form || !different())
    {
        return 1;
    }
    for (i = 0; i < table->nf; i++)             /* all of it, or nothing */
    {
        int type = table->f[i].type;
        if (type == T_FORMULA || box[i]->flags & CF_DISABLED)
        {
            continue;
        }
        if ((!strcmp(had[i], in_box(i)) && !fresh) || cell_make(table, i, in_box(i), id, out))
        {
            if (!(table->f[i].flags & FF_NEEDED) || *in_box(i))
            {
                continue;
            }
            complain("%s must not be empty.", table->f[i].name);
        }
        say(why);
        ctl_focus(box[i]);
        return 0;
    }
    r = fresh ? row_new(table) : row_find(table, id);
    if (!r)
    {
        say(why);
        return 0;
    }
    old = fresh ? NULL : r;
    keep_undo(table, old, r->id);
    for (i = 0; i < table->nf; i++)
    {
        if (table->f[i].type != T_FORMULA && !(box[i]->flags & CF_DISABLED) && (fresh || strcmp(had[i], in_box(i))))
        {
            cell_set(table, r, i, in_box(i));
        }
        free(had[i]);
        had[i] = strdup(in_box(i));
    }
    id = r->id;
    {
        long keep = id;
        changed();
        go_to(keep);
    }
    return 1;
}

/* ---- its buttons ---- */

static void step(int by)
{
    long i = id ? row_index(table, id) + by : by > 0 ? table->n : table->n - 1;
    if (!record_store())
    {
        return;
    }
    if (i < 0 || i >= table->n)
    {
        say(by < 0 ? "This is the first one." : "This is the last one.");
        return;
    }
    id = table->row[i]->id;
    fill();
    say("");
    if (shown == table)
    {
        go_to(id);
    }
}

void on_record_bar(FORM *f, CONTROL *c)
{
    int i = (int)ctl_value(c), k = toolbar_choice(c);
    (void)f;
    if (i < 2)
    {
        step(i ? 1 : -1);
    }
    else if (i == 3)
    {
        record_show(table, 0);
    }
    else if (i == 4 && id)
    {
        long next = row_index(table, id);
        TABLE *t = table;
        if (delete_record(t, id, 1) && form && t->n)
        {
            id = t->row[next < t->n ? next : t->n - 1]->id;
            fill();
        }
    }
    else if (i == 6 && k >= 0 && k < nleads && id && record_store())
    {
        TABLE *to = leads[k].t;
        int field = leads[k].f, m;
        char b[LONGEST + 1];
        row_title(table, row_find(table, id), b);
        record_show(to, 0);
        if (form && table == to)
        {
            ctl_set_edit(box[field], b);
            for (m = 0; m < to->nf; m++)
            {
                if (m != field && box[m]->type == CT_EDIT)
                {
                    ctl_focus(box[m]);
                    break;
                }
            }
        }
    }
}

/* a double click on what belongs to it */
void on_related(FORM *f, CONTROL *c)
{
    long row = ctl_value(c), tag;
    (void)f;
    if (row >= 0)
    {
        tag = table_tag(c, (int)row);
        record_show(leads[tag / 0x1000000L].t, tag % 0x1000000L);
    }
}

void on_record_save(FORM *f, CONTROL *c)
{
    int fresh = !id;
    (void)f;
    (void)c;
    if (different() && record_store())
    {
        if (fresh)
        {
            record_show(table, 0);
            say("Saved. Here is the next one.");
        }
        else
        {
            say("Saved.");
        }
    }
}

void on_record_done(FORM *f, CONTROL *c)
{
    on_record_close(f, c);
}

void on_record_close(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (record_store() || app_yes("Close it, and forget what was changed?"))
    {
        record_close();
    }
}

void on_record_key(FORM *f, CONTROL *c)
{
    int scan = f->keycode >> 8 & 255;
    (void)c;
    if (!(f->keycode & 255) && (scan == 0x49 || scan == 0x51))      /* Page up, page down */
    {
        step(scan == 0x49 ? -1 : 1);
        f->keycode = 0;
    }
}
