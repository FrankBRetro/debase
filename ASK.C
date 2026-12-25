/* Debase: the window for questions. Its upper half writes simple ones, the lower one has the SQL.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "DEBASE.H"

enum { ROWS = 5 };
static CONTROL *const line[ROWS] = { &query_s1, &query_s2, &query_s3, &query_s4, &query_s5 };

static void say(const char *s)
{
    ctl_set_text(&query_said, s);
}

/* the question goes into the lines, broken at spaces */
static void write_lines(const char *s)
{
    char b[100];
    int i;
    for (i = 0; i < ROWS; i++)
    {
        int most = line[i]->max, n = strlen(s);
        if (n > most)
        {
            for (n = most; n > most / 2 && s[n] != ' '; n--)
            {
            }
            n = s[n] == ' ' ? n : most;
        }
        sprintf(b, "%.*s", n, s);
        ctl_set_text(line[i], b);
        s += n;
        s += *s == ' ';
    }
    if (*s)
    {
        say("It is longer than there is room here. A script can ask it.");
    }
}

static void read_lines(char *s)
{
    int i;
    *s = 0;
    for (i = 0; i < ROWS; i++)
    {
        if (*ctl_text(line[i]))
        {
            strcat(strcat(s, *s ? " " : ""), ctl_text(line[i]));
        }
    }
}

static TABLE *from(void)
{
    char b[NAMELEN + 2];
    ctl_line(&query_from, b, sizeof b);
    return table_named(b);
}

/* the fields, in all boxes that need them */
static void fields(void)
{
    TABLE *t = from();
    char b[MAXFIELDS * (NAMELEN + 1) + 20], c[MAXFIELDS * (NAMELEN + 8) + 40];
    int i;
    strcpy(b, "-");
    strcpy(c, "Count them");
    table_clear(&query_fields);
    for (i = 0; t && i < t->nf; i++)
    {
        int k = t->f[i].type;
        strcat(strcat(b, "\n"), t->f[i].name);
        if (k == T_NUMBER || k == T_MONEY || k == T_FORMULA)
        {
            strcat(strcat(c, "\nSum of "), t->f[i].name);
        }
        table_add(&query_fields, t->f[i].name, BLACK, i);
    }
    ctl_redraw(&query_fields);
    ctl_set_text(&query_f1, b);
    ctl_set_text(&query_f2, b);
    ctl_set_text(&query_sort, b);
    ctl_set_text(&query_per, b);
    ctl_set_text(&query_sum, c);
    ctl_set(&query_f1, 0);
    ctl_set(&query_f2, 0);
    ctl_set(&query_sort, 0);
    ctl_set(&query_per, 0);
    ctl_set(&query_sum, 0);
    ctl_set(&query_o1, 0);
    ctl_set(&query_o2, 0);
}

static void all_tables(TABLE *want)
{
    char b[MAXTABLES * (NAMELEN + 1) + 1];
    int i, row = 0;
    *b = 0;
    for (i = 0; i < ntables; i++)
    {
        strcat(strcat(b, i ? "\n" : ""), tables[i]->name);
        row = tables[i] == want ? i : row;
    }
    ctl_set_text(&query_from, b);
    ctl_set(&query_from, ntables ? row : -1);
    fields();
}

void ask_show(int n)
{
    all_tables(shown);
    ctl_set_text(&query_v1, "");
    ctl_set_text(&query_v2, "");
    ctl_set(&query_down, 0);
    say("");
    ctl_set_text(&query_name, n >= 0 ? queries[n].name : "");
    write_lines(n >= 0 ? queries[n].sql : "");
    form_show(&frm_query);
}

void ask_again(void)
{
    if (frm_query.win)
    {
        all_tables(from());
    }
}

void on_from(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    fields();
}

void on_ask(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
}

static void condition(TABLE *t, CONTROL *field, CONTROL *how, CONTROL *value, char *s)
{
    static const char *const signs[] = { "=", "<>", "<", "<=", ">", ">=", "HAS", "IS EMPTY", "IS NOT EMPTY" };
    int n = (int)ctl_value(field) - 1, k = (int)ctl_value(how), number;
    char b[NAMELEN + 4], v[40];
    const char *p = ctl_text(value);
    if (n < 0 || n >= t->nf || k < 0)
    {
        return;
    }
    sql_name(t->f[n].name, b);
    strcat(s, strstr(s, " WHERE ") ? " AND " : " WHERE ");
    strcat(strcat(strcat(s, b), " "), signs[k]);
    if (k > 6)
    {
        return;
    }
    number = t->f[n].type == T_NUMBER || t->f[n].type == T_MONEY || t->f[n].type == T_FORMULA;
    if (t->f[n].type == T_YESNO)
    {
        strcpy(v, strchr("yYjJ1tT", *p) && *p ? "yes" : "no");
    }
    else if (number && *p && strspn(p, "0123456789.-") == strlen(p))
    {
        strcpy(v, p);
    }
    else
    {
        long d = t->f[n].type == T_DATE ? date_parse(p) : DATE_NONE;
        if (d != DATE_NONE)
        {
            date_format(d, "'%y-%m-%D'", v, sizeof v);
        }
        else
        {
            char *q = v;
            *q++ = '\'';
            for (; *p && q < v + 36; p++)
            {
                if (*p == '\'')
                {
                    *q++ = '\'';
                }
                *q++ = *p;
            }
            strcpy(q, "'");
        }
    }
    strcat(strcat(s, " "), v);
}

void on_write(FORM *f, CONTROL *c)
{
    static char s[MAXFIELDS * (NAMELEN + 6) + 400];
    char b[NAMELEN + 4], t_[NAMELEN + 4];
    TABLE *t = from();
    int per = (int)ctl_value(&query_per) - 1, sort = (int)ctl_value(&query_sort) - 1, i, n = 0;
    (void)f;
    (void)c;
    if (!t)
    {
        return;
    }
    strcpy(s, "SELECT ");
    if (per >= 0)
    {
        char w[60];
        sql_name(t->f[per].name, b);
        ctl_line(&query_sum, w, sizeof w);
        strcat(s, b);
        if (ctl_value(&query_sum) > 0)
        {
            sql_name(w + 7, t_);
            sprintf(s + strlen(s), ", SUM(%s) AS Total", t_);
        }
        else
        {
            strcat(s, ", COUNT(*) AS Total");
        }
    }
    else
    {
        for (i = table_picked(&query_fields, -1); i >= 0; i = table_picked(&query_fields, i))
        {
            sql_name(t->f[table_tag(&query_fields, i)].name, b);
            strcat(strcat(s, n++ ? ", " : ""), b);
        }
        if (!n)
        {
            strcat(s, "*");
        }
    }
    sql_name(t->name, t_);
    strcat(strcat(s, " FROM "), t_);
    condition(t, &query_f1, &query_o1, &query_v1, s);
    condition(t, &query_f2, &query_o2, &query_v2, s);
    if (per >= 0)
    {
        sql_name(t->f[per].name, b);
        strcat(strcat(s, " GROUP BY "), b);
        if (sort < 0 && ctl_value(&query_down))
        {
            strcat(s, " ORDER BY Total DESC");
        }
    }
    if (sort >= 0)
    {
        sql_name(t->f[sort].name, b);
        strcat(strcat(strcat(s, " ORDER BY "), b), ctl_value(&query_down) ? " DESC" : "");
    }
    say("");
    write_lines(s);
}

void on_run(FORM *f, CONTROL *c)
{
    char s[SQL_MOST], name[NAMELEN + 1], b[60];
    RESULT *r;
    int n;
    (void)f;
    (void)c;
    read_lines(s);
    if (!*s)
    {
        on_write(NULL, NULL);
        read_lines(s);
    }
    if (!record_store())
    {
        return;
    }
    graf_mouse(BUSYBEE, NULL);
    r = sql_run(s);
    graf_mouse(ARROW, NULL);
    if (!r)
    {
        say(why);
        return;
    }
    if (r->changed >= 0)
    {
        sprintf(b, r->changed == 1 ? "One record was changed." : "%ld records were changed.", r->changed);
        result_free(r);
        after_change();
        say(b);
        return;
    }
    sprintf(name, "%.24s", ctl_text(&query_name));
    n = query_named(name);
    sprintf(b, r->n == 1 ? "One line." : "%ld lines.", r->n);
    say(b);
    show_answer(r, n >= 0 && !strcmp(queries[n].sql, s) ? name : "", s);
}

void on_keep_query(FORM *f, CONTROL *c)
{
    char s[SQL_MOST], name[NAMELEN + 1];
    int n;
    (void)f;
    (void)c;
    read_lines(s);
    if (!*s)
    {
        say("There is no question yet.");
        return;
    }
    sprintf(name, "%.24s", ctl_text(&query_name));
    n = query_named(name);
    if (n >= 0 && strcmp(queries[n].sql, s) && stricmp(name, asked) && !app_yes("There is a question of this name. Replace it?"))
    {
        return;
    }
    if (!query_put(name, s))
    {
        say(why);
        ctl_focus(&query_name);
        return;
    }
    changed();
    say("Kept. It is in the list on the left of the main window.");
}
