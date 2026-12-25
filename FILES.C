/* Debase: the file, and tables from and for other programs.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "BASE.H"
#include <easy.h>
#include <folder.h>
#include <date.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The file is a text:
 *   DEBASE 1
 *   T|name|next number               a table; then its fields and records
 *   F|name|kind|flags|width|extra
 *   R|number|cell|cell...            in a text \p is a bar, \n a new line, \\ a \
 *   Q|name|question */

typedef struct OUT
{
    char *b;
    long n, room;
    int bad;
} OUT;

static void put(OUT *o, const char *s, int coded)
{
    long n = strlen(s);
    char *p;
    if (o->bad)
    {
        return;
    }
    if (o->n + 2 * n + 3 > o->room)
    {
        long room = (o->n + 2 * n) * 3 / 2 + 4000;
        char *q = realloc(o->b, room);
        if (!q)
        {
            q = realloc(o->b, room = o->n + 2 * n + 3);
        }
        if (!q)
        {
            o->bad = 1;
            return;
        }
        o->b = q;
        o->room = room;
    }
    for (p = o->b + o->n; *s; s++)
    {
        if (coded && (*s == '|' || *s == '\\' || *s == '\n'))
        {
            *p++ = '\\';
            *p++ = *s == '|' ? 'p' : *s == '\n' ? 'n' : '\\';
        }
        else if (!coded || *s != '\r')
        {
            *p++ = *s;
        }
    }
    *p = 0;
    o->n = p - o->b;
}

static char *all_of(OUT *o, long *size)
{
    if (o->bad)
    {
        free(o->b);
        complain("There is not enough memory.", NULL);
        return NULL;
    }
    *size = o->n;
    return o->b;
}

char *base_text(long *size)
{
    OUT o;
    char b[60];
    int i, k;
    long n;
    memset(&o, 0, sizeof o);
    put(&o, "DEBASE 1\r\n", 0);
    for (i = 0; i < ntables; i++)
    {
        TABLE *t = tables[i];
        sprintf(b, "T|%s|%ld\r\n", t->name, t->next);
        put(&o, b, 0);
        for (k = 0; k < t->nf; k++)
        {
            FIELD *f = &t->f[k];
            sprintf(b, "F|%s|%s|%d|%d|", f->name, type_names[f->type], f->flags, f->width);
            put(&o, b, 0);
            put(&o, f->extra ? f->extra : "", 1);
            put(&o, "\r\n", 0);
        }
        for (n = 0; n < t->n; n++)
        {
            sprintf(b, "R|%ld", t->row[n]->id);
            put(&o, b, 0);
            for (k = 0; k < t->nf; k++)
            {
                put(&o, "|", 0);
                if (t->row[n]->v[k])
                {
                    put(&o, t->row[n]->v[k], 1);
                }
            }
            put(&o, "\r\n", 0);
        }
    }
    for (i = 0; i < nqueries; i++)
    {
        put(&o, "Q|", 0);
        put(&o, queries[i].name, 0);
        put(&o, "|", 0);
        put(&o, queries[i].sql, 1);
        put(&o, "\r\n", 0);
    }
    return all_of(&o, size);
}

/* the next part of a line, decoded where it stands. NULL: there is none */
static char *part(char **s)
{
    char *p = *s, *q = p, *b = p;
    if (!p)
    {
        return NULL;
    }
    while (*p && *p != '|')
    {
        if (*p == '\\' && p[1])
        {
            p++;
            *q++ = *p == 'p' ? '|' : *p == 'n' ? '\n' : *p;
            p++;
        }
        else
        {
            *q++ = *p++;
        }
    }
    *s = *p ? p + 1 : NULL;
    *q = 0;
    return b;
}

static int kind_of(const char *s)
{
    int i;
    for (i = 0; i < T_KINDS && stricmp(type_names[i], s); i++)
    {
    }
    return i < T_KINDS ? i : T_TEXT;
}

int base_load(const char *path)
{
    char *t = file_read(path, NULL), *l, *next, *s, *a, *b, *c, *d;
    TABLE *in = NULL;
    int ok = 1, k;
    if (!t)
    {
        return complain("%s can't be read.", file_name(path));
    }
    if (strncmp(t, "DEBASE", 6))
    {
        free(t);
        return complain("%s is not a database of Debase.", file_name(path));
    }
    base_clear();
    for (l = t; *l && ok; l = next)
    {
        next = l + strcspn(l, "\r\n");
        while (*next == '\r' || *next == '\n')
        {
            *next++ = 0;
        }
        if (l[1] != '|')
        {
            continue;
        }
        s = l + 2;
        a = part(&s);
        if (*l == 'T')
        {
            in = table_new(a);
            b = part(&s);
            if (in && b)
            {
                in->next = atol(b);
            }
            ok = in != NULL;
        }
        else if (*l == 'F' && in && !in->n)
        {
            b = part(&s);
            c = part(&s);
            d = part(&s);
            k = field_new(in, a, kind_of(b ? b : ""), part(&s), c ? atoi(c) : 0);
            ok = k >= 0;
            if (ok && d && atoi(d) > 0)
            {
                in->f[k].width = atoi(d);
            }
        }
        else if (*l == 'R' && in)
        {
            long was = in->next;
            ROW *r = row_new(in);
            ok = r != NULL;
            for (k = 0; ok && k < in->nf && s; k++)
            {
                b = part(&s);
                if (*b)
                {
                    r->v[k] = strdup(b);
                    ok = r->v[k] != NULL || complain("There is not enough memory.", NULL);
                }
            }
            if (ok && atol(a) > 0)              /* they are in order; one that is not gets another number */
            {
                long id = atol(a);
                if (in->n < 2 || id > in->row[in->n - 2]->id)
                {
                    r->id = id;
                    in->next = was > id ? was : id + 1;
                }
            }
        }
        else if (*l == 'Q')
        {
            b = part(&s);
            query_put(a, b ? b : "");
        }
    }
    free(t);
    if (!ok)
    {
        base_clear();
    }
    dirty = 0;
    return ok;
}

/* ---- tables with commas ---- */

static void put_cell(OUT *o, const char *s, int plain)
{
    char b[2 * LONGEST + 4], *q = b;
    if (!plain)
    {
        *q++ = '"';
    }
    for (; *s; s++)
    {
        if (*s == '"')
        {
            *q++ = '"';
        }
        *q++ = *s;
    }
    strcpy(q, plain ? "" : "\"");
    put(o, b, 0);
}

static int plain(int type)
{
    return type == T_NUMBER || type == T_MONEY || type == T_DATE || type == T_YESNO;
}

char *csv_of_table(TABLE *t, ROW **rows, long n, long *size)
{
    OUT o;
    char b[LONGEST + 1];
    long i;
    int k;
    memset(&o, 0, sizeof o);
    rows = rows ? rows : t->row;
    for (k = 0; k < t->nf; k++)
    {
        put(&o, k ? "," : "", 0);
        put(&o, t->f[k].name, 0);
    }
    put(&o, "\r\n", 0);
    for (i = 0; i < n; i++)
    {
        for (k = 0; k < t->nf; k++)
        {
            put(&o, k ? "," : "", 0);
            cell_show(t, rows[i], k, b);
            put_cell(&o, b, plain(t->f[k].type) || !*b);
        }
        put(&o, "\r\n", 0);
    }
    return all_of(&o, size);
}

char *csv_of_result(RESULT *r, long *size)
{
    OUT o;
    long i;
    int k;
    memset(&o, 0, sizeof o);
    for (k = 0; k < r->nc; k++)
    {
        put(&o, k ? "," : "", 0);
        put_cell(&o, r->name[k], !strchr(r->name[k], ','));
    }
    put(&o, "\r\n", 0);
    for (i = 0; i < r->n; i++)
    {
        for (k = 0; k < r->nc; k++)
        {
            put(&o, k ? "," : "", 0);
            put_cell(&o, r->row[i][k], r->right[k] || !*r->row[i][k]);
        }
        put(&o, "\r\n", 0);
    }
    return all_of(&o, size);
}

/* the next cell of a line. 0: it was the last one */
static int cell(char **s, char *b, int size, int comma)
{
    char *p = *s;
    int n = 0, quoted = *p == '"';
    p += quoted;
    while (*p && (quoted || (*p != comma && *p != '\r' && *p != '\n')))
    {
        if (quoted && *p == '"')
        {
            if (p[1] != '"')
            {
                quoted = 0;
                p++;
                continue;
            }
            p++;
        }
        if (n < size - 1 && *p != '\r')
        {
            b[n++] = *p;
        }
        p++;
    }
    b[n] = 0;
    if (*p == comma)
    {
        *s = p + 1;
        return 1;
    }
    p += *p == '\r';
    p += *p == '\n';
    *s = p;
    return 0;
}

/* a name for a field from the head of a column */
static void field_name_of(TABLE *t, char *b, int n)
{
    int i, k = 0;
    for (i = 0; b[i] && k < NAMELEN; i++)
    {
        if (isalnum((unsigned char)b[i]) || b[i] & 128 || b[i] == '_' || (k && (b[i] == ' ' || b[i] == '-')))
        {
            b[k++] = b[i];
        }
    }
    while (k && b[k - 1] == ' ')
    {
        k--;
    }
    b[k] = 0;
    if (!name_ok(b) || field_named(t, b) >= 0 || !stricmp(b, "id"))
    {
        sprintf(b, "Field %d", n + 1);
    }
}

/* the kind that fits all that is in a column: they are texts at first */
static void guess(TABLE *t, int f)
{
    static const char kinds[] = { T_DATE, T_NUMBER, T_YESNO };
    char b[LONGEST + 1], x[LONGEST + 1];
    long i, some = 0, cents = 0;
    int k;
    for (k = 0; k < 3; k++)
    {
        some = cents = 0;
        t->f[f].type = kinds[k];
        for (i = 0; i < t->n; i++)
        {
            const char *s = t->row[i]->v[f];
            if (!s)
            {
                continue;
            }
            if (kinds[k] == T_YESNO && stricmp(s, "yes") && stricmp(s, "no") && stricmp(s, "true") && stricmp(s, "false"))
            {
                break;
            }
            if (kinds[k] == T_NUMBER && ((*s == '0' && isdigit((unsigned char)s[1])) || *s == '+' || strchr(s, ' ')))       /* telephone numbers and the like */
            {
                break;
            }
            strcpy(b, s);
            if (!cell_make(t, f, b, 0, x))
            {
                break;
            }
            some++;
            cents += strlen(b) > 3 && b[strlen(b) - 3] == '.';
        }
        if (i == t->n && some)
        {
            break;
        }
    }
    t->f[f].type = T_TEXT;
    if (k < 3)
    {
        field_change(t, f, t->f[f].name, kinds[k] == T_NUMBER && cents == some ? T_MONEY : kinds[k], NULL, 0);
    }
}

long csv_import(char *s, TABLE **into, const char *name)
{
    char b[LONGEST + 1], head[NAMELEN + 20];
    int f[MAXFIELDS], cols = 0, go, comma, i, fresh = !*into;
    long n = 0;
    TABLE *t = *into;
    i = strcspn(s, "\r\n");
    comma = memchr(s, '\t', i) ? '\t' : memchr(s, ';', i) && !memchr(s, ',', i) ? ';' : ',';
    if (!i || (!memchr(s, comma, i) && fresh && i > NAMELEN))
    {
        complain("This is not a table with the names of its columns in the first line.", NULL);
        return -1;
    }
    if (fresh && (t = table_new(name)) == NULL)
    {
        return -1;
    }
    do
    {
        go = cell(&s, b, sizeof b, comma);
        if (cols < MAXFIELDS)
        {
            if (fresh)
            {
                sprintf(head, "%.40s", b);
                field_name_of(t, head, cols);
                f[cols] = field_new(t, head, T_TEXT, NULL, 0);
            }
            else
            {
                f[cols] = field_named(t, b);
                if (f[cols] >= 0 && t->f[f[cols]].type == T_FORMULA)
                {
                    f[cols] = -1;
                }
            }
            cols++;
        }
    }
    while (go);
    for (i = 0; i < cols && f[i] < 0; i++)
    {
    }
    if (i == cols)
    {
        complain("None of the columns has the name of a field of %s.", t->name);
        return -1;
    }
    while (*s)
    {
        ROW *r = row_new(t);
        int some = 0;
        i = 0;
        do
        {
            go = cell(&s, b, sizeof b, comma);
            if (r && i < cols && f[i] >= 0 && *b)
            {
                some |= cell_set(t, r, f[i], b);       /* what does not fit stays empty */
            }
            i++;
        }
        while (go);
        if (!r)
        {
            break;
        }
        if (some)
        {
            n++;
        }
        else
        {
            row_drop(t, r->id);
            t->next--;
        }
    }
    for (i = 0; i < t->nf && fresh; i++)
    {
        guess(t, i);
    }
    *into = t;
    dirty = 1;
    return n;
}
