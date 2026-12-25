/* Debase: tables, fields and records.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "BASE.H"
#include <date.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

TABLE *tables[MAXTABLES];
int ntables;
QUERY queries[MAXQUERIES];
int nqueries;
int dirty;
char why[130];
const char *const type_names[T_KINDS] = { "Text", "Number", "Money", "Date", "Yes/no", "Choice", "Link", "Formula" };

int complain(const char *text, const char *about)
{
    char b[50];
    sprintf(b, "%.40s", about ? about : "");
    sprintf(why, text, b);
    return 0;
}

static int no_memory(void)
{
    return complain("There is not enough memory.", NULL);
}

static char *copy(const char *s)
{
    char *p = s && *s ? malloc(strlen(s) + 1) : NULL;
    if (p)
    {
        strcpy(p, s);
    }
    return p;
}

int letters_in(const char *hay, const char *needle)
{
    int i, j;
    for (i = 0; !*needle || hay[i]; i++)
    {
        for (j = 0; needle[j] && tolower((unsigned char)hay[i + j]) == tolower((unsigned char)needle[j]); j++)
        {
        }
        if (!needle[j])
        {
            return 1;
        }
    }
    return 0;
}

/* ---- names ---- */

int name_ok(const char *name)
{
    int i, n = strlen(name);
    if (!n || *name == ' ' || name[n - 1] == ' ' || isdigit((unsigned char)*name))
    {
        return complain(n ? "%s: a name begins with a letter." : "It needs a name.", name);
    }
    if (n > NAMELEN)
    {
        return complain("%s is too long for a name: 24 letters are the most.", name);
    }
    for (i = 0; i < n; i++)
    {
        if (!isalnum((unsigned char)name[i]) && name[i] != ' ' && name[i] != '_' && name[i] != '-' && !(name[i] & 128))
        {
            return complain("%s: a name has letters, digits, spaces, - and _ in it.", name);
        }
    }
    return 1;
}

TABLE *table_named(const char *name)
{
    int i;
    for (i = 0; i < ntables; i++)
    {
        if (!stricmp(tables[i]->name, name))
        {
            return tables[i];
        }
    }
    return NULL;
}

int field_named(TABLE *t, const char *name)
{
    int i;
    for (i = 0; i < t->nf; i++)
    {
        if (!stricmp(t->f[i].name, name))
        {
            return i;
        }
    }
    return -1;
}

int query_named(const char *name)
{
    int i;
    for (i = 0; i < nqueries; i++)
    {
        if (!stricmp(queries[i].name, name))
        {
            return i;
        }
    }
    return -1;
}

int query_put(const char *name, const char *sql)
{
    int n = query_named(name);
    char *s;
    if (!name_ok(name))
    {
        return 0;
    }
    if (table_named(name))
    {
        return complain("There is a table %s already.", name);
    }
    if (n < 0 && nqueries == MAXQUERIES)
    {
        return complain("There are 40 queries already, and that is the most.", NULL);
    }
    s = copy(sql);
    if (!s)
    {
        return no_memory();
    }
    if (n < 0)
    {
        n = nqueries++;
        strcpy(queries[n].name, name);
    }
    else
    {
        free(queries[n].sql);
    }
    queries[n].sql = s;
    dirty = 1;
    return 1;
}

void query_drop(int n)
{
    if (n >= 0 && n < nqueries)
    {
        free(queries[n].sql);
        memmove(&queries[n], &queries[n + 1], (--nqueries - n) * sizeof(QUERY));
        dirty = 1;
    }
}

/* ---- tables and fields ---- */

TABLE *table_new(const char *name)
{
    TABLE *t;
    if (!name_ok(name))
    {
        return NULL;
    }
    if (table_named(name) || query_named(name) >= 0)
    {
        complain("%s is there already.", name);
        return NULL;
    }
    if (ntables == MAXTABLES)
    {
        complain("There are 30 tables already, and that is the most.", NULL);
        return NULL;
    }
    t = calloc(1, sizeof(TABLE));
    if (!t)
    {
        no_memory();
        return NULL;
    }
    strcpy(t->name, name);
    t->next = 1;
    tables[ntables++] = t;
    dirty = 1;
    return t;
}

static void forget_calc(FIELD *f)
{
    if (f->calc)
    {
        node_free(f->calc);
        f->calc = NULL;
    }
}

void formulas_again(void)
{
    int i, k;
    for (i = 0; i < ntables; i++)
    {
        for (k = 0; k < tables[i]->nf; k++)
        {
            forget_calc(&tables[i]->f[k]);
        }
    }
}

int table_rename(TABLE *t, const char *name)
{
    int i, k;
    if (!name_ok(name))
    {
        return 0;
    }
    if ((table_named(name) && table_named(name) != t) || query_named(name) >= 0)
    {
        return complain("%s is there already.", name);
    }
    for (i = 0; i < ntables; i++)
    {
        for (k = 0; k < tables[i]->nf; k++)
        {
            FIELD *f = &tables[i]->f[k];
            if (f->type == T_LINK && f->extra && !stricmp(f->extra, t->name))
            {
                char *s = copy(name);
                if (s)
                {
                    free(f->extra);
                    f->extra = s;
                }
            }
        }
    }
    strcpy(t->name, name);
    formulas_again();
    dirty = 1;
    return 1;
}

void row_free(TABLE *t, ROW *r)
{
    int i;
    if (r)
    {
        for (i = 0; i < t->nf; i++)
        {
            free(r->v[i]);
        }
        free(r);
    }
}

static void table_free(TABLE *t)
{
    long i;
    int k;
    for (i = 0; i < t->n; i++)
    {
        row_free(t, t->row[i]);
    }
    for (k = 0; k < t->nf; k++)
    {
        free(t->f[k].extra);
        forget_calc(&t->f[k]);
    }
    free(t->row);
    free(t);
}

void base_clear(void)
{
    while (ntables)
    {
        table_free(tables[--ntables]);
    }
    while (nqueries)
    {
        free(queries[--nqueries].sql);
    }
    dirty = 0;
}

TABLE *link_table(const FIELD *f)
{
    return f->type == T_LINK && f->extra ? table_named(f->extra) : NULL;
}

/* links to it become texts with what they showed */
void table_drop(TABLE *t)
{
    int i, k;
    for (i = 0; i < ntables; i++)
    {
        for (k = 0; k < tables[i]->nf && tables[i] != t; k++)
        {
            if (link_table(&tables[i]->f[k]) == t)
            {
                field_change(tables[i], k, tables[i]->f[k].name, T_TEXT, NULL, tables[i]->f[k].flags);
            }
        }
    }
    for (i = 0; tables[i] != t; i++)
    {
    }
    memmove(&tables[i], &tables[i + 1], (--ntables - i) * sizeof *tables);
    table_free(t);
    formulas_again();
    dirty = 1;
}

static int usual_width(int type, const char *name)
{
    static const char wide[T_KINDS] = { 18, 9, 10, 11, 5, 12, 18, 10 };
    int n = strlen(name) + 2;
    return n > wide[type] ? n : wide[type];
}

/* is this a field that can be? */
static int field_ok(TABLE *t, int n, const char *name, int type, const char *extra)
{
    int k = field_named(t, name);
    if (!name_ok(name))
    {
        return 0;
    }
    if (!stricmp(name, "id"))
    {
        return complain("Every record has a number called id already.", NULL);
    }
    if (k >= 0 && k != n)
    {
        return complain("There is a field %s already.", name);
    }
    if (type < 0 || type >= T_KINDS)
    {
        return complain("%s has a kind that Debase does not know.", name);
    }
    if (type >= T_CHOICE && (!extra || !*extra))
    {
        return complain(type == T_CHOICE ? "%s needs its choices, with ; between them." : type == T_LINK ? "%s needs the table that it leads to." : "%s needs a formula, such as price * pieces.", name);
    }
    return 1;
}

int field_new(TABLE *t, const char *name, int type, const char *extra, int flags)
{
    FIELD *f;
    long i;
    if (!field_ok(t, -1, name, type, extra))
    {
        return -1;
    }
    if (t->nf == MAXFIELDS)
    {
        complain("A table has 30 fields at the most.", NULL);
        return -1;
    }
    for (i = 0; i < t->n; i++)
    {
        ROW *r = realloc(t->row[i], sizeof(ROW) + t->nf * sizeof(char *));
        if (!r)
        {
            no_memory();
            return -1;                          /* those before it are a bit longer, which does no harm */
        }
        r->v[t->nf] = NULL;
        t->row[i] = r;
    }
    f = &t->f[t->nf];
    memset(f, 0, sizeof *f);
    strcpy(f->name, name);
    f->type = type;
    f->flags = flags;
    f->extra = copy(extra);
    f->width = usual_width(type, name);
    dirty = 1;
    return t->nf++;
}

int field_change(TABLE *t, int n, const char *name, int type, const char *extra, int flags)
{
    FIELD *f = &t->f[n], was = *f;
    char b[LONGEST + 1], c[LONGEST + 1], *q;
    long i;
    int lost = 0, other;
    if (!field_ok(t, n, name, type, extra))
    {
        return -1;
    }
    if (type == T_FORMULA && !formula_check(t, extra))
    {
        return -1;
    }
    other = type != was.type || (type == T_LINK && stricmp(extra, was.extra));
    if (other || type == T_CHOICE)
    {
        for (i = 0; i < t->n; i++)
        {
            ROW *r = t->row[i];
            *f = was;
            cell_show(t, r, n, b);
            f->calc = NULL;
            f->type = type;
            f->flags = 0;
            f->extra = (char *)extra;
            q = NULL;
            if (*b && type != T_FORMULA)
            {
                if (cell_make(t, n, b, r->id, c))
                {
                    q = copy(c);
                }
                else
                {
                    lost++;
                }
            }
            free(r->v[n]);
            r->v[n] = q;
        }
    }
    *f = was;
    f->calc = NULL;
    if (was.calc)
    {
        node_free(was.calc);
    }
    q = copy(extra);
    free(f->extra);
    f->extra = q;
    f->type = type;
    f->flags = flags;
    if (other)
    {
        f->width = usual_width(type, name);
    }
    if (name != f->name)
    {
        strcpy(f->name, name);
    }
    formulas_again();
    dirty = 1;
    return lost;
}

void field_drop(TABLE *t, int n)
{
    long i;
    if (n < 0 || n >= t->nf || t->nf < 2)
    {
        return;
    }
    for (i = 0; i < t->n; i++)
    {
        ROW *r = t->row[i];
        free(r->v[n]);
        memmove(&r->v[n], &r->v[n + 1], (t->nf - n - 1) * sizeof(char *));
    }
    formulas_again();
    free(t->f[n].extra);
    memmove(&t->f[n], &t->f[n + 1], (--t->nf - n) * sizeof(FIELD));
    dirty = 1;
}

void field_move(TABLE *t, int from, int to)
{
    FIELD f;
    long i;
    int step = to > from ? 1 : -1, k;
    if (from < 0 || to < 0 || from >= t->nf || to >= t->nf || from == to)
    {
        return;
    }
    formulas_again();
    f = t->f[from];
    for (k = from; k != to; k += step)
    {
        t->f[k] = t->f[k + step];
    }
    t->f[to] = f;
    for (i = 0; i < t->n; i++)
    {
        char **v = t->row[i]->v, *s = v[from];
        for (k = from; k != to; k += step)
        {
            v[k] = v[k + step];
        }
        v[to] = s;
    }
    dirty = 1;
}

/* ---- records ---- */

static int more_rows(TABLE *t)
{
    if (t->n == t->room)
    {
        ROW **q = realloc(t->row, (t->room * 3 / 2 + 32) * sizeof *q);
        if (!q)
        {
            return no_memory();
        }
        t->row = q;
        t->room = t->room * 3 / 2 + 32;
    }
    return 1;
}

static ROW *empty_row(TABLE *t, long id)
{
    ROW *r = calloc(1, sizeof(ROW) + (t->nf ? t->nf - 1 : 0) * sizeof(char *));
    if (!r)
    {
        no_memory();
        return NULL;
    }
    r->id = id;
    return r;
}

ROW *row_new(TABLE *t)
{
    ROW *r = more_rows(t) ? empty_row(t, t->next) : NULL;
    if (r)
    {
        t->next++;
        t->row[t->n++] = r;
        dirty = 1;
    }
    return r;
}

ROW *row_copy(TABLE *t, const ROW *r)
{
    ROW *q = empty_row(t, r->id);
    int i;
    for (i = 0; q && i < t->nf; i++)
    {
        q->v[i] = copy(r->v[i]);
    }
    return q;
}

/* the place of the first one with at least this number */
static long place(TABLE *t, long id)
{
    long a = 0, b = t->n;
    while (a < b)
    {
        long m = (a + b) / 2;
        if (t->row[m]->id < id)
        {
            a = m + 1;
        }
        else
        {
            b = m;
        }
    }
    return a;
}

long row_index(TABLE *t, long id)
{
    long i = place(t, id);
    return i < t->n && t->row[i]->id == id ? i : -1;
}

ROW *row_find(TABLE *t, long id)
{
    long i = row_index(t, id);
    return i < 0 ? NULL : t->row[i];
}

int row_put(TABLE *t, ROW *r)
{
    long i = place(t, r->id);
    if (i < t->n && t->row[i]->id == r->id)
    {
        row_free(t, t->row[i]);
    }
    else
    {
        if (!more_rows(t))
        {
            return 0;
        }
        memmove(&t->row[i + 1], &t->row[i], (t->n++ - i) * sizeof *t->row);
    }
    t->row[i] = r;
    t->next = r->id >= t->next ? r->id + 1 : t->next;
    dirty = 1;
    return 1;
}

static long links(TABLE *t, long id, int empty)
{
    long n = 0, i;
    int a, k;
    for (a = 0; a < ntables; a++)
    {
        for (k = 0; k < tables[a]->nf; k++)
        {
            if (link_table(&tables[a]->f[k]) != t)
            {
                continue;
            }
            for (i = 0; i < tables[a]->n; i++)
            {
                char **v = &tables[a]->row[i]->v[k];
                if (*v && atol(*v) == id)
                {
                    n++;
                    if (empty)
                    {
                        free(*v);
                        *v = NULL;
                    }
                }
            }
        }
    }
    return n;
}

long links_to(TABLE *t, long id)
{
    return links(t, id, 0);
}

void row_drop(TABLE *t, long id)
{
    long i = row_index(t, id);
    if (i >= 0)
    {
        links(t, id, 1);
        row_free(t, t->row[i]);
        memmove(&t->row[i], &t->row[i + 1], (--t->n - i) * sizeof *t->row);
        dirty = 1;
    }
}

/* ---- what is in a cell ---- */

/* 1,234.50 and the like; 0: it is not a number */
static int number_in(const char *s, double *v)
{
    char b[40], *e;
    int n = 0;
    while (*s == ' ' || (unsigned char)*s == 0x9c || *s == '$')
    {
        s++;
    }
    for (; *s && n < 39; s++)
    {
        if (*s == ',' && isdigit((unsigned char)s[1]) && (!s[2] || (isdigit((unsigned char)s[2]) && !s[3])))
        {
            b[n++] = '.';                       /* 12,50 */
        }
        else if (*s != ',' && *s != ' ')
        {
            b[n++] = *s;
        }
    }
    b[n] = 0;
    *v = strtod(b, &e);
    return n && !*e && !*s && *v < 1e15 && *v > -1e15;
}

static int same_begin(const char *a, const char *b)
{
    return !strnicmp(a, b, strlen(b));
}

/* the record that is meant: its title, the beginning of only one, or its number */
static long link_of(TABLE *to, const char *s)
{
    char b[LONGEST + 1];
    long i, found = 0, begins = 0, id = 0;
    for (i = 0; i < to->n; i++)
    {
        row_title(to, to->row[i], b);
        if (!stricmp(b, s))
        {
            return to->row[i]->id;
        }
        if (same_begin(b, s))
        {
            begins++;
            found = to->row[i]->id;
        }
    }
    if (begins == 1)
    {
        return found;
    }
    i = strspn(s, "0123456789");
    if (i && !s[i] && row_find(to, id = atol(s)))
    {
        return id;
    }
    if (begins)
    {
        complain("Several records begin with %s.", s);
    }
    else
    {
        char a[140];
        sprintf(a, "There is no %%s in %s.", to->name);
        complain(a, s);
    }
    return 0;
}

int cell_make(TABLE *t, int n, const char *typed, long id, char *out)
{
    const FIELD *f = &t->f[n];
    const char *s = typed;
    double v;
    long d, i;
    int k;
    *out = 0;
    s += strspn(s, " ");
    if (*s)
    {
        switch (f->type)
        {
            case T_TEXT:
                sprintf(out, "%.*s", LONGEST, typed);
                break;
            case T_NUMBER:
            case T_MONEY:
                if (!number_in(s, &v))
                {
                    return complain("%s is not a number.", s);
                }
                sprintf(out, f->type == T_MONEY ? "%.2f" : "%.10g", v);
                break;
            case T_DATE:
                d = !stricmp(s, "today") ? date_today() : date_parse(s);
                if (d == DATE_NONE)
                {
                    return complain("%s is not a day. 2026-12-25 and 25.12.2026 are.", s);
                }
                date_format(d, "%y-%m-%D", out, 20);
                break;
            case T_YESNO:
                if (strchr("yYjJxXtT1", *s))
                {
                    strcpy(out, "1");
                }
                else if (!strchr("nNfF0", *s))
                {
                    return complain("%s is neither yes nor no.", s);
                }
                break;
            case T_CHOICE:
            {
                const char *p = f->extra, *best = NULL;
                int whole = 0;
                for (; p && *p; p += *p == ';')
                {
                    p += strspn(p, " ");
                    k = strcspn(p, ";");
                    if (!strnicmp(p, s, strlen(s)) && strlen(s) <= k && !whole)
                    {
                        whole = strlen(s) == k;
                        best = whole || !best ? p : best;
                    }
                    p += k;
                }
                if (!best)
                {
                    return complain("%s is not one of the choices.", s);
                }
                sprintf(out, "%.*s", (int)strcspn(best, ";"), best);
                break;
            }
            case T_LINK:
            {
                TABLE *to = link_table(f);
                if (!to)
                {
                    return complain("The table %s is not there.", f->extra);
                }
                d = link_of(to, s);
                if (!d)
                {
                    return 0;
                }
                sprintf(out, "%ld", d);
                break;
            }
            default:
                return complain("%s is worked out by its formula.", f->name);
        }
    }
    if (f->flags & FF_UNIQUE && *out)
    {
        for (i = 0; i < t->n; i++)
        {
            if (t->row[i]->id != id && t->row[i]->v[n] && !stricmp(t->row[i]->v[n], out))
            {
                return complain("%s is there already, and may be only once.", s);
            }
        }
    }
    return 1;
}

int cell_set(TABLE *t, ROW *r, int f, const char *typed)
{
    char b[LONGEST + 1], *q;
    if (!cell_make(t, f, typed, r->id, b))
    {
        return 0;
    }
    q = copy(b);
    if (*b && !q)
    {
        return no_memory();
    }
    free(r->v[f]);
    r->v[f] = q;
    dirty = 1;
    return 1;
}

char *cell_show(TABLE *t, const ROW *r, int n, char *b)
{
    static int deep;
    const FIELD *f = &t->f[n];
    const char *v = r->v[n];
    *b = 0;
    if (f->type == T_FORMULA)
    {
        formula_value(t, r, n, b);
    }
    else if (v && f->type == T_YESNO)
    {
        strcpy(b, "Yes");
    }
    else if (v && f->type == T_LINK)
    {
        TABLE *to = link_table(f);
        ROW *q = to ? row_find(to, atol(v)) : NULL;
        if (q && deep < 4)
        {
            deep++;
            row_title(to, q, b);
            deep--;
        }
    }
    else if (v)
    {
        strcpy(b, v);
    }
    return b;
}

/* the first field; a number if there is nothing in it */
char *row_title(TABLE *t, const ROW *r, char *b)
{
    if (t->nf)
    {
        cell_show(t, r, 0, b);
    }
    if (!t->nf || !*b)
    {
        sprintf(b, "%ld", r->id);
    }
    return b;
}

const char *row_lacks(TABLE *t, const ROW *r)
{
    int i;
    for (i = 0; i < t->nf; i++)
    {
        if (t->f[i].flags & FF_NEEDED && t->f[i].type != T_FORMULA && !r->v[i])
        {
            return t->f[i].name;
        }
    }
    return NULL;
}

int has_words(TABLE *t, const ROW *r, const char *words)
{
    char w[40], b[LONGEST + 1];
    while (*(words += strspn(words, " ")))
    {
        int n = strcspn(words, " "), i;
        sprintf(w, "%.*s", n > 39 ? 39 : n, words);
        for (i = 0; i < t->nf && !letters_in(cell_show(t, r, i, b), w); i++)
        {
        }
        if (i == t->nf)
        {
            return 0;
        }
        words += n;
    }
    return 1;
}
