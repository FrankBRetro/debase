/* The port for scripts and other programs, "DEBASE". A name with spaces stands in "". id is a record's number.
 *   SQL question            the answer: its names, then the lines, with a tab between the columns. For INSERT and the like: how many
 *   VALUE question          only the first cell of the answer
 *   TABLES                  name|records, a line each       FIELDS table: name|kind|more          QUESTIONS: their names
 *   SHOW name [words]       a table or a question in the window; the records with these words      SHOWN: what it is
 *   COUNT [name]            the records of a table; without a name the lines that are shown         LIST: the lines that are shown
 *   FIND table words        id and first field of the records that have them, a line each
 *   GET table id [field]    one field, or Name=value for all, a line each
 *   PUT table id field=value              ADD table field=value|field=value...: the answer is the id          DELETE table id
 *   KEEP name question      EDIT table id: opens its window
 *   REPORT path [title]     LETTERS path pattern-path       CHART PIE|BARS path        of what is shown
 *   IMPORT path             EXPORT path       OPEN path     SAVE
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "DEBASE.H"
#include <strex.h>

static char *out;
static long used, room;

static void add(const char *s, int how)         /* how: what comes before it, if it is not the first */
{
    long n = strlen(s);
    if (used + n + 2 > room)
    {
        long more = (room + n) * 3 / 2 + 400;
        char *q = realloc(out, more);
        if (!q)
        {
            return;
        }
        out = q;
        room = more;
    }
    if (used && how)
    {
        out[used++] = how;
    }
    strcpy(out + used, s);
    used += n;
}

static long given(void)
{
    strex_result(out ? out : "");
    free(out);
    out = NULL;
    used = room = 0;
    return STREX_OK;
}

static int is(const char *a, const char *b)
{
    return !stricmp(a, b);
}

static long number(long n)
{
    char b[16];
    sprintf(b, "%ld", n);
    strex_result(b);
    return STREX_OK;
}

static long bad(void)
{
    return strex_fail(why);
}

/* the next word, or what is in "" */
static char *next(char **s)
{
    char *p = *s + strspn(*s, " "), *e;
    if (*p == '"')
    {
        e = strchr(++p, '"');
        e = e ? e : p + strlen(p);
    }
    else
    {
        e = p + strcspn(p, " ");
    }
    *s = *e ? e + 1 : e;
    *e = 0;
    *s += strspn(*s, " ");
    return p;
}

static TABLE *the_table(char **s)
{
    char *n = next(s);
    TABLE *t = table_named(n);
    if (!t)
    {
        complain("There is no table %s.", n);
    }
    return t;
}

static ROW *the_row(TABLE *t, char **s)
{
    char *n = next(s);
    ROW *r = t ? row_find(t, atol(n)) : NULL;
    if (t && !r)
    {
        complain("There is no record %s.", n);
    }
    return r;
}

/* field=value, which may go on after a | */
static int values(TABLE *t, ROW *r, char *s, int more)
{
    while (s && *s)
    {
        char *e = more ? strchr(s, '|') : NULL, *v = strchr(s, '=');
        int f, n;
        if (e)
        {
            *e++ = 0;
        }
        if (!v || v > s + strlen(s))
        {
            return complain("%s: field=value is expected.", s);
        }
        *v++ = 0;
        n = strlen(s);
        while (n && s[n - 1] == ' ')
        {
            s[--n] = 0;
        }
        f = field_named(t, s);
        if (f < 0)
        {
            return complain("There is no field %s.", s);
        }
        if (!cell_set(t, r, f, v))
        {
            return 0;
        }
        s = e;
    }
    return 1;
}

static void edit_later(char *s)
{
    TABLE *t = the_table(&s);
    if (t)
    {
        record_show(t, atol(s));
    }
}

static void lines(int with_names)
{
    char b[LONGEST + 1];
    long i;
    int k;
    for (k = 0; k < shown_columns() && with_names; k++)
    {
        add(shown_name(k), k ? '\t' : 0);
    }
    for (i = 0; i < shown_count(); i++)
    {
        for (k = 0; k < shown_columns(); k++)
        {
            add(shown_cell(i, k, b), k ? '\t' : '\n');
        }
    }
}

static long command(char *cmd, char *arg)
{
    char b[LONGEST + 60];
    int i, k;
    long n;
    TABLE *t;
    ROW *r;
    if (is(cmd, "SQL") || is(cmd, "VALUE"))
    {
        RESULT *q = sql_run(arg);
        if (!q)
        {
            return bad();
        }
        if (q->changed >= 0)
        {
            n = q->changed;
            result_free(q);
            after_change();
            return number(n);
        }
        if (cmd[0] == 'V')
        {
            add(q->n ? q->row[0][0] : "", 0);
        }
        else
        {
            for (i = 0; i < q->nc; i++)
            {
                add(q->name[i], i ? '\t' : 0);
            }
            for (n = 0; n < q->n; n++)
            {
                for (i = 0; i < q->nc; i++)
                {
                    add(q->row[n][i], i ? '\t' : '\n');
                }
            }
        }
        result_free(q);
        return given();
    }
    if (is(cmd, "TABLES"))
    {
        for (i = 0; i < ntables; i++)
        {
            sprintf(b, "%s|%ld", tables[i]->name, tables[i]->n);
            add(b, '\n');
        }
        return given();
    }
    if (is(cmd, "QUESTIONS"))
    {
        for (i = 0; i < nqueries; i++)
        {
            add(queries[i].name, '\n');
        }
        return given();
    }
    if (is(cmd, "FIELDS"))
    {
        t = the_table(&arg);
        for (i = 0; t && i < t->nf; i++)
        {
            sprintf(b, "%s|%s|%s", t->f[i].name, type_names[t->f[i].type], t->f[i].extra ? t->f[i].extra : "");
            add(b, '\n');
        }
        return t ? given() : bad();
    }
    if (is(cmd, "SHOW"))
    {
        char *s = next(&arg);
        t = table_named(s);
        i = query_named(s);
        if (t)
        {
            show_table(t);
            look_for(arg);
            return STREX_OK;
        }
        if (i < 0)
        {
            complain("There is no table or question %s.", s);
            return bad();
        }
        return show_query(i) ? STREX_OK : bad();
    }
    if (is(cmd, "SHOWN"))
    {
        strex_result(shown || answer ? shown_title() : "");
        return STREX_OK;
    }
    if (is(cmd, "COUNT"))
    {
        if (!*arg)
        {
            return number(shown_count());
        }
        t = the_table(&arg);
        return t ? number(t->n) : bad();
    }
    if (is(cmd, "LIST"))
    {
        lines(1);
        return given();
    }
    if (is(cmd, "FIND"))
    {
        t = the_table(&arg);
        for (n = 0; t && n < t->n; n++)
        {
            if (has_words(t, t->row[n], arg))
            {
                char v[LONGEST + 1];
                sprintf(b, "%ld %s", t->row[n]->id, row_title(t, t->row[n], v));
                add(b, '\n');
            }
        }
        return t ? given() : bad();
    }
    if (is(cmd, "GET") && strchr(arg, ' '))     /* a single word is an object, for the command that all programs have */
    {
        t = the_table(&arg);
        r = the_row(t, &arg);
        if (!r)
        {
            return bad();
        }
        if (*arg)
        {
            k = field_named(t, next(&arg));
            if (k < 0)
            {
                return strex_fail("There is no such field.");
            }
            strex_result(cell_show(t, r, k, b));
            return STREX_OK;
        }
        for (k = 0; k < t->nf; k++)
        {
            int m = sprintf(b, "%s=", t->f[k].name);
            cell_show(t, r, k, b + m);
            add(b, '\n');
        }
        return given();
    }
    if (is(cmd, "PUT"))
    {
        t = the_table(&arg);
        r = the_row(t, &arg);
        if (!r)
        {
            return bad();
        }
        keep_undo(t, r, r->id);
        i = values(t, r, arg, 0);
        changed();
        return i ? STREX_OK : bad();
    }
    if (is(cmd, "ADD"))
    {
        const char *s;
        t = the_table(&arg);
        r = t ? row_new(t) : NULL;
        if (!r)
        {
            return bad();
        }
        n = r->id;
        i = values(t, r, arg, 1);
        s = i ? row_lacks(t, r) : NULL;
        if (s)
        {
            i = complain("%s must not be empty.", s);
        }
        if (!i)
        {
            row_drop(t, n);
            return bad();
        }
        keep_undo(t, NULL, n);
        changed();
        return number(n);
    }
    if (is(cmd, "DELETE"))
    {
        t = the_table(&arg);
        r = the_row(t, &arg);
        return r && delete_record(t, r->id, 0) ? STREX_OK : bad();
    }
    if (is(cmd, "EDIT"))
    {
        char *p = arg;
        sprintf(b, "%.200s", arg);
        t = the_table(&p);
        r = the_row(t, &p);
        if (!r)
        {
            return bad();
        }
        strex_later(edit_later, b);
        return STREX_OK;
    }
    if (is(cmd, "KEEP"))
    {
        char *s = next(&arg);
        if (!query_put(s, arg))
        {
            return bad();
        }
        changed();
        return STREX_OK;
    }
    if (is(cmd, "REPORT") || is(cmd, "LETTERS"))
    {
        char *p = next(&arg), *t_ = NULL;
        long size;
        if (cmd[0] == 'R')
        {
            out = report_make(*arg ? arg : shown_title(), 0, 1, 60, &size);
        }
        else
        {
            t_ = file_read(arg, NULL);
            out = t_ ? letters_make(t_, &size) : NULL;
            if (!t_)
            {
                complain("%s can't be read.", arg);
            }
            free(t_);
        }
        if (!out)
        {
            return bad();
        }
        i = write_text(p, "TXT", out, size);
        free(out);
        out = NULL;
        return i ? STREX_OK : strex_fail("The file can't be written.");
    }
    if (is(cmd, "CHART"))
    {
        char *s = next(&arg);
        if ((!is(s, "PIE") && !is(s, "BARS")) || !*arg)
        {
            return strex_fail("PIE or BARS and a path are expected.");
        }
        return chart_file(is(s, "BARS"), arg) ? STREX_OK : bad();
    }
    if (is(cmd, "SAVE"))
    {
        return store() ? STREX_OK : strex_fail("The database can't be written.");
    }
    if (is(cmd, "EXPORT"))
    {
        long size;
        char *s = shown_csv(&size);
        i = write_text(arg, "CSV", s, size);
        free(s);
        return i ? STREX_OK : strex_fail("Nothing is shown, or the file can't be written.");
    }
    if (is(cmd, "IMPORT") || is(cmd, "OPEN"))
    {
        i = bring(arg, 0);
        return i < 0 ? bad() : number(i);
    }
    return STREX_UNKNOWN;
}

void port_open(void)
{
    strex_open("DEBASE", command);
}
