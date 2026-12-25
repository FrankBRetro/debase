/* Debase: reports, letters and charts of what the window shows.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "DEBASE.H"
#include <meta.h>

typedef struct OUT
{
    char *b;
    long n, room;
    int bad, line, lines, page;
} OUT;

static void put(OUT *o, const char *s)
{
    long n = strlen(s);
    if (o->n + n + 1 > o->room)
    {
        long room = (o->n + n) * 3 / 2 + 2000;
        char *q = o->bad ? NULL : realloc(o->b, room);
        if (!q)
        {
            o->bad = 1;
            return;
        }
        o->b = q;
        o->room = room;
    }
    strcpy(o->b + o->n, s);
    o->n += n;
}

static char *all_of(OUT *o, long *size)
{
    if (o->bad || !o->b)
    {
        free(o->b);
        complain("There is not enough memory.", NULL);
        return NULL;
    }
    *size = o->n;
    return o->b;
}

/* ---- the report: a text, with a new page every so many lines ---- */

static int wide[MAXFIELDS], right[MAXFIELDS], cols, from;
static const char *heading;

static void row(OUT *o, char *const *cell, int ruled);

static void end_line(OUT *o, char *b)
{
    int n = strlen(b);
    while (n && b[n - 1] == ' ')
    {
        n--;
    }
    strcpy(b + n, "\r\n");
    put(o, b);
    o->line++;
}

static void top(OUT *o)
{
    char b[LONGEST + 60], d[20], *names[MAXFIELDS];
    int k, len = 0;
    date_format(date_today(), "%y-%m-%D", d, sizeof d);
    for (k = from; k < cols; k++)
    {
        names[k] = (char *)shown_name(k);
        len += wide[k] + 2;
    }
    len = len < 40 ? 40 : len > 200 ? 200 : len;
    o->page++;
    o->line = 0;
    sprintf(b, "%-*.*s%s", len - 12, len - 14, heading, d);
    if (o->lines)
    {
        sprintf(b, "%-*.*s%s  %d", len - 16, len - 18, heading, d, o->page);
    }
    end_line(o, b);
    *b = 0;
    end_line(o, b);
    row(o, names, 1);
}

static void need(OUT *o, int n)
{
    if (o->lines && o->line + n > o->lines)
    {
        put(o, "\f");
        top(o);
    }
}

static void row(OUT *o, char *const *cell, int ruled)
{
    static char b[MAXFIELDS * 42 + 4];
    int k, n = 0;
    for (k = from; k < cols; k++)
    {
        n += sprintf(b + n, right[k] ? "%*.*s  " : "%-*.*s  ", wide[k], wide[k], cell[k] ? cell[k] : "");
    }
    end_line(o, b);
    if (ruled)
    {
        for (n = 0, k = from; k < cols; k++)
        {
            memset(b + n, '-', wide[k]);
            n += wide[k];
            strcpy(b + n, "  ");
            n += 2;
        }
        end_line(o, b);
    }
}

static void totals(OUT *o, const double *sum, const char *points, const char *what)
{
    char b[MAXFIELDS][24], *cell[MAXFIELDS], w[LONGEST + 20];
    int k, any = 0;
    for (k = from; k < cols; k++)
    {
        cell[k] = "";
        if (right[k])
        {
            sprintf(b[k], "%.*f", points[k], sum[k]);
            if ((int)strlen(b[k]) > wide[k])
            {
                b[k][wide[k]] = 0;
            }
            cell[k] = b[k];
            any = 1;
        }
    }
    if (any)
    {
        if (!right[from])
        {
            sprintf(w, "%.200s", what);
            cell[from] = w;
        }
        need(o, 2);
        row(o, cell, 0);
        *w = 0;
        end_line(o, w);
    }
}

char *report_make(const char *title, int group, int sums, int lines, long *size)
{
    OUT o;
    char b[LONGEST + 60], *cell[MAXFIELDS], points[MAXFIELDS], last[LONGEST + 1], what[LONGEST + 12];
    double sum[MAXFIELDS], part[MAXFIELDS];
    long i, n = shown_count();
    int k, first = 1;
    if (!n)
    {
        complain("Nothing is shown.", NULL);
        return NULL;
    }
    memset(&o, 0, sizeof o);
    o.lines = lines < 10 ? 0 : lines;
    cols = shown_columns();
    from = group && cols > 1;
    heading = title;
    for (k = 0; k < cols; k++)
    {
        right[k] = shown_right(k);
        wide[k] = strlen(shown_name(k));
        points[k] = 0;
        sum[k] = part[k] = 0;
    }
    for (i = 0; i < n; i++)
    {
        for (k = 0; k < cols; k++)
        {
            int len = strlen(shown_cell(i, k, b));
            const char *p = strchr(b, '.');
            wide[k] = len > wide[k] ? len : wide[k];
            if (right[k])
            {
                sum[k] += strtod(b, NULL);
                points[k] = p && strlen(p + 1) > points[k] ? strlen(p + 1) : points[k];
            }
        }
    }
    for (k = 0; k < cols; k++)
    {
        if (right[k] && sums)
        {
            int len = sprintf(b, "%.*f", points[k], sum[k]);
            wide[k] = len > wide[k] ? len : wide[k];
        }
        sum[k] = 0;
        wide[k] = wide[k] > 40 ? 40 : wide[k];
        cell[k] = malloc(LONGEST + 1);
        if (!cell[k])
        {
            while (k)
            {
                free(cell[--k]);
            }
            return all_of(&o, size);
        }
    }
    *last = 0;
    top(&o);
    for (i = 0; i < n; i++)
    {
        for (k = 0; k < cols; k++)
        {
            shown_cell(i, k, cell[k]);
        }
        if (from && (first || stricmp(last, cell[0])))
        {
            if (!first && sums)
            {
                sprintf(what, "%s in all", *last ? last : "These");
                totals(&o, part, points, what);
            }
            else if (!first)
            {
                *b = 0;
                end_line(&o, b);
            }
            for (k = 0; k < cols; k++)
            {
                part[k] = 0;
            }
            strcpy(last, cell[0]);
            need(&o, 3);
            sprintf(b, "%s: %s", shown_name(0), last);
            end_line(&o, b);
            first = 0;
        }
        need(&o, 1);
        row(&o, cell, 0);
        for (k = 0; k < cols; k++)
        {
            if (right[k])
            {
                double v = strtod(cell[k], NULL);
                part[k] += v;
                sum[k] += v;
            }
        }
    }
    if (sums)
    {
        if (from)
        {
            sprintf(what, "%s in all", *last ? last : "These");
            totals(&o, part, points, what);
        }
        else
        {
            *b = 0;
            end_line(&o, b);
        }
        totals(&o, sum, points, "Everything");
    }
    for (k = 0; k < cols; k++)
    {
        free(cell[k]);
    }
    return all_of(&o, size);
}

/* ---- letters: a text with {Name} and the like in it, once for each line that is shown ---- */

char *letters_make(const char *t, long *size)
{
    OUT o;
    char b[LONGEST + 1], name[NAMELEN + 2];
    long i;
    int k, some = 0;
    memset(&o, 0, sizeof o);
    for (i = 0; i < shown_count(); i++)
    {
        const char *s = t;
        if (i)
        {
            put(&o, "\f");
        }
        while (*s)
        {
            int n = strcspn(s, "{");
            char c[2] = { 0, 0 };
            while (n)                           /* put likes a 0 at the end */
            {
                int m = n > LONGEST ? LONGEST : n;
                memcpy(b, s, m);
                b[m] = 0;
                put(&o, b);
                s += m;
                n -= m;
            }
            if (!*s)
            {
                break;
            }
            n = strcspn(s + 1, "}\r\n");
            if (s[n + 1] == '}' && n <= NAMELEN)
            {
                sprintf(name, "%.*s", n, s + 1);
                for (k = 0; k < shown_columns() && stricmp(name, shown_name(k)); k++)
                {
                }
                if (k < shown_columns() || !stricmp(name, "Today"))
                {
                    if (k < shown_columns())
                    {
                        shown_cell(i, k, b);
                    }
                    else
                    {
                        date_format(date_today(), "%d %B %y", b, 40);
                    }
                    put(&o, b);
                    some = 1;
                    s += n + 2;
                    continue;
                }
            }
            c[0] = *s++;
            put(&o, c);
        }
    }
    if (!some)
    {
        free(o.b);
        complain("The text has no {Name} in it: a field that is shown, in these brackets.", NULL);
        return NULL;
    }
    return all_of(&o, size);
}

/* ---- the windows for that ---- */

/* beside the database */
static void to_text(const char *name, char *b, long size)
{
    char p[150];
    strcpy(p, base_path);
    strcpy((char *)file_name(p), name);
    if (!b)
    {
        app_say(why);
    }
    else if (!write_text(p, "TXT", b, size))
    {
        app_say("The text can't be written.");
    }
    else if (!share_open("TEXT", p))
    {
        char s[150];
        sprintf(s, "TeXT was not found in the folder of programs. The text is in %.60s.", p);
        app_say(s);
    }
    free(b);
}

void m_report(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (shown_count())
    {
        ctl_set_text(&report_title, shown_title());
        ctl_enable(&report_group, shown_columns() > 1);
        form_show(&frm_report);
    }
}

static char *wanted(long *size)
{
    return report_make(ctl_text(&report_title), (int)ctl_value(&report_group), (int)ctl_value(&report_sums), atoi(ctl_text(&report_lines)), size);
}

void on_report_show(FORM *f, CONTROL *c)
{
    long size;
    char *b = wanted(&size);
    (void)f;
    (void)c;
    to_text("REPORT.TXT", b, size);
}

void on_report_save(FORM *f, CONTROL *c)
{
    static char p[140] = "REPORT.TXT";
    long size;
    char *b = wanted(&size);
    (void)f;
    (void)c;
    if (!b)
    {
        app_say(why);
    }
    else if (file_pick(p, "Save the report as a text", "*.TXT") && *file_name(p) && (!file_exists(p) || app_yes("This file is there already. Replace it?")) && !write_text(p, "TXT", b, size))
    {
        app_say("The file can't be written.");
    }
    free(b);
}

void m_letter(FORM *f, CONTROL *c)
{
    static char p[140];
    char *t, *b;
    long size;
    (void)f;
    (void)c;
    if (!shown_count() || !file_pick(p, "A text with {Name}, {Town}... in it", "*.TXT") || !*file_name(p))
    {
        return;
    }
    t = file_read(p, NULL);
    if (!t)
    {
        app_say("The text can't be read.");
        return;
    }
    b = letters_make(t, &size);
    free(t);
    to_text("LETTERS.TXT", b, size);
}

/* ---- the chart ---- */

enum { MOST = 40 };
static CHART chart;
static CHARTITEM items[MOST];
static char *names[MOST];
static int nitems, bars, number_col[MAXFIELDS];

static char *value(long v, int brief, char *b)
{
    if (brief || !(v % 100))
    {
        sprintf(b, "%ld", v / 100);
    }
    else
    {
        sprintf(b, "%s%ld.%02ld", v < 0 ? "-" : "", labs(v) / 100, labs(v) % 100);
    }
    return b;
}

/* lines with the same name are added up */
static void gather(int name, int val)
{
    char b[LONGEST + 1];
    double sum[MOST];
    long i;
    int k;
    while (nitems)
    {
        free(names[--nitems]);
    }
    for (i = 0; i < shown_count(); i++)
    {
        shown_cell(i, name, b);
        for (k = 0; k < nitems && strcmp(names[k], b); k++)
        {
        }
        if (k == MOST)
        {
            continue;
        }
        if (k == nitems)
        {
            names[k] = strdup(*b ? b : "-");
            if (!names[k])
            {
                break;
            }
            sum[k] = 0;
            nitems++;
        }
        if (val < 0)
        {
            sum[k] += 1;
        }
        else
        {
            sum[k] += strtod(shown_cell(i, val, b), NULL);
        }
    }
    for (k = 0; k < nitems; k++)
    {
        items[k].name = names[k];
        items[k].mark = 0;
        items[k].value = sum[k] > 2e7 ? 2000000000L : sum[k] < 0 ? 0 : (long)(sum[k] * 100 + 0.5);
        chart_color(k, &items[k].color, &items[k].pattern);
    }
}

static void picture(CHART *t, int w, int h)
{
    if (!nitems)
    {
        draw_color(BLACK);
        draw_text(8, 8, "There is nothing to show.");
    }
    else if (bars)
    {
        chart_bars(t, w, h, items, nitems, value);
    }
    else
    {
        chart_pie(t, w, h, items, nitems, value);
    }
}

void on_chart_draw(FORM *f, CONTROL *c)
{
    GRECT r;
    (void)f;
    ctl_rect(c, &r);
    picture(&chart, r.w, r.h);
}

void on_chart_what(FORM *f, CONTROL *c)
{
    int n = (int)ctl_value(&chart_values);
    (void)f;
    (void)c;
    gather((int)ctl_value(&chart_names), n > 0 ? number_col[n - 1] : -1);
    ctl_redraw(&chart_picture);
}

void on_chart_bar(FORM *f, CONTROL *c)
{
    (void)f;
    bars = ctl_value(c) == 1;
    ctl_redraw(&chart_picture);
}

/* the boxes for what is shown now: names from the first column, values from the last one with numbers */
static void columns(void)
{
    char a[MAXFIELDS * (NAMELEN + 1) + 1], b[MAXFIELDS * (NAMELEN + 1) + 20];
    int k, n = 0;
    *a = 0;
    strcpy(b, "How many");
    for (k = 0; k < shown_columns(); k++)
    {
        strcat(strcat(a, k ? "\n" : ""), shown_name(k));
        if (shown_right(k))
        {
            strcat(strcat(b, "\n"), shown_name(k));
            number_col[n++] = k;
        }
    }
    ctl_set_text(&chart_names, a);
    ctl_set_text(&chart_values, b);
    ctl_set(&chart_names, 0);
    ctl_set(&chart_values, n);
}

void chart_show(void)
{
    if (shown_count())
    {
        columns();
        ctl_set(&chart_bar, bars);
        on_chart_what(NULL, NULL);
        form_show(&frm_chart);
    }
}

void chart_again(void)
{
    if (frm_chart.win)
    {
        int was = (int)ctl_value(&chart_names), v = (int)ctl_value(&chart_values);
        char a[NAMELEN + 2], b[NAMELEN + 2];
        ctl_line(&chart_names, a, sizeof a);
        columns();
        ctl_line(&chart_names, b, sizeof b);
        if (was > 0 && was < shown_columns() && !strcmp(shown_name(was), a))
        {
            ctl_set(&chart_names, was);
            ctl_set(&chart_values, v);
        }
        on_chart_what(NULL, NULL);
    }
}

/* a double click on a part looks for it in the list */
void on_chart_click(FORM *f, CONTROL *c)
{
    int i;
    (void)c;
    if (f->clicks > 1 && shown && (i = chart_at(&chart, (int)f->x, (int)f->y)) >= 0 && i < nitems)
    {
        look_for(names[i]);
        form_show(&frm_main);
    }
}

int chart_file(int as_bars, const char *path)
{
    int was = bars, k, col = -1, ok = 0;
    for (k = 0; k < shown_columns(); k++)
    {
        col = shown_right(k) ? k : col;
    }
    if (!shown_count())
    {
        return complain("Nothing is shown.", NULL);
    }
    gather(0, col);
    bars = as_bars;
    if (meta_begin(path, 480, 270))
    {
        draw_color(BLACK);
        picture(NULL, 480, 270);
        ok = meta_end();
    }
    bars = was;
    if (frm_chart.win)
    {
        on_chart_what(NULL, NULL);
    }
    return ok || complain("The file can't be written.", NULL);
}
