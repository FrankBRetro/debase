/* Debase: the window with the tables and their records, menus and files.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "DEBASE.H"
#include <tos.h>

char base_path[140];
TABLE *shown;
RESULT *answer;
char asked[NAMELEN + 1];
char *asked_sql;
static ROW **view;                              /* the records that are shown, in their order */
static long nview;
static int sort_by = -2, sort_down;             /* the field; -1 the number, which is as they came */
static char look[32];
static int failed;
static struct { TABLE *t; ROW *r; long id; } undo;             /* r NULL: the record was new */

/* ---- what is shown ---- */

long shown_count(void)
{
    return shown ? nview : answer ? answer->n : 0;
}

int shown_columns(void)
{
    return shown ? shown->nf : answer ? answer->nc : 0;
}

const char *shown_name(int col)
{
    return shown ? shown->f[col].name : answer->name[col];
}

int shown_right(int col)
{
    if (shown)
    {
        int k = shown->f[col].type;
        char b[LONGEST + 1];
        return k == T_NUMBER || k == T_MONEY || (k == T_FORMULA && shown->n && formula_value(shown, shown->row[0], col, b));
    }
    return answer->right[col];
}

char *shown_cell(long row, int col, char *b)
{
    if (shown)
    {
        return cell_show(shown, view[row], col, b);
    }
    return strcpy(b, answer->row[row][col]);
}

const char *shown_title(void)
{
    return shown ? shown->name : *asked ? asked : "Answer";
}

typedef struct SORT
{
    ROW *r;
    char *s;
    double n;
} SORT;
static int numbers;

static int by_key(const void *a, const void *b)
{
    const SORT *x = a, *y = b;
    int r;
    if (numbers)
    {
        r = x->n < y->n ? -1 : x->n > y->n;
    }
    else
    {
        r = stricmp(x->s ? x->s : "", y->s ? y->s : "");
    }
    r = sort_down ? -r : r;
    return r ? r : x->r->id < y->r->id ? -1 : 1;
}

/* the records with the words that are looked for, sorted */
static void make_view(void)
{
    long i;
    char b[LONGEST + 1];
    free(view);
    nview = 0;
    view = shown ? malloc((shown->n + 1) * sizeof *view) : NULL;
    if (!view)
    {
        return;
    }
    for (i = 0; i < shown->n; i++)
    {
        if (!*look || has_words(shown, shown->row[i], look))
        {
            view[nview++] = shown->row[i];
        }
    }
    if (sort_by >= 0 && sort_by < shown->nf && nview > 1)
    {
        SORT *s = calloc(nview, sizeof *s);
        numbers = shown_right(sort_by);
        for (i = 0; s && i < nview; i++)
        {
            s[i].r = view[i];
            cell_show(shown, view[i], sort_by, b);
            if (numbers)
            {
                s[i].n = *b ? strtod(b, NULL) : -1e30;
            }
            else
            {
                s[i].s = strdup(b);
            }
        }
        if (s)
        {
            qsort(s, nview, sizeof *s, by_key);
            for (i = 0; i < nview; i++)
            {
                view[i] = s[i].r;
                free(s[i].s);
            }
            free(s);
        }
    }
    else if (sort_by == -1 && sort_down)
    {
        for (i = 0; i < nview / 2; i++)
        {
            ROW *r = view[i];
            view[i] = view[nview - 1 - i];
            view[nview - 1 - i] = r;
        }
    }
}

static void keep_widths(void)
{
    int k;
    for (k = 0; shown && k < shown->nf; k++)
    {
        int w = grid_width(&main_data, k);
        if (w > 0 && w != shown->f[k].width)
        {
            shown->f[k].width = w;
            dirty = 1;
        }
    }
}

static void status(void)
{
    char b[200], w[70] = "";
    const char *s = shown && sort_by >= 0 && sort_by < shown->nf ? shown->f[sort_by].name : "";
    if (*s)
    {
        sprintf(w, ", sorted by %s%s", s, sort_down ? ", the other way round" : "");
    }
    if (shown && *look)
    {
        sprintf(b, "%s: %ld of %ld records%s", shown->name, nview, shown->n, w);
    }
    else if (shown)
    {
        sprintf(b, shown->n ? "%s: %ld records%s" : "%s has no records yet. Type into the empty line, or choose New.", shown->name, shown->n, w);
    }
    else if (answer)
    {
        sprintf(b, answer->of ? "%s: %ld records of %s" : "%s: %ld lines", shown_title(), answer->n, answer->of ? answer->of->name : "");
    }
    else
    {
        strcpy(b, ntables ? "Choose a table." : "An empty database. Table > New table... begins, and File has sample data to try.");
    }
    ctl_set_text(&main_line, b);
}

static void buttons(void)
{
    static const char table_only[] = { 0, 5, 8 };
    int i, rec = shown || (answer && answer->of), has = shown_count() > 0;
    for (i = 0; i < 3; i++)
    {
        toolbar_enable(&main_bar, table_only[i], shown != NULL);
    }
    toolbar_enable(&main_bar, 1, rec && has);
    toolbar_enable(&main_bar, 2, rec && has);
    toolbar_enable(&main_bar, 3, undo.t != NULL);
    toolbar_enable(&main_bar, 11, has);
    toolbar_enable(&main_bar, 12, has);
    menu_enable(&menu_m_undo, undo.t != NULL);
    menu_enable(&menu_m_new, shown != NULL);
    menu_enable(&menu_m_design, shown != NULL);
    menu_enable(&menu_m_sort, shown != NULL);
    menu_enable(&menu_m_record, rec && has);
    menu_enable(&menu_m_delete, rec && has);
    menu_enable(&menu_m_report, has);
    menu_enable(&menu_m_letter, has);
    menu_enable(&menu_m_chart, has);
    menu_enable(&menu_m_export, has);
    menu_enable(&menu_m_sheet, has);
    menu_enable(&menu_m_copy, has);
    menu_enable(&menu_m_drop, shown || *asked);
    menu_enable(&menu_m_change, *asked);
}

/* the grid, as big as what is shown; a table has an empty line at its end for the next record */
static void show_grid(void)
{
    int k, n = shown_columns();
    grid_size(&main_data, (int)shown_count() + (shown != NULL), n ? n : 1);
    for (k = 0; k < n; k++)
    {
        int w = shown ? shown->f[k].width : answer->width[k] + 1;
        grid_set_width(&main_data, k, w > 40 ? 40 : w < 5 ? 5 : w);
    }
    ctl_redraw(&main_data);
    status();
    buttons();
}

void show_what(void)
{
    int i, row = -1;
    table_clear(&main_what);
    for (i = 0; i < ntables; i++)
    {
        table_add(&main_what, tables[i]->name, BLACK, i);
        row = tables[i] == shown ? i : row;
    }
    for (i = 0; i < nqueries; i++)
    {
        table_add(&main_what, queries[i].name, app_colours >= 16 ? BLUE : BLACK, 1000 + i);
        row = !shown && !stricmp(queries[i].name, asked) ? ntables + i : row;
    }
    ctl_set(&main_what, row);
    ctl_redraw(&main_what);
}

void show_table(TABLE *t)
{
    if (grid_typed(&main_data))
    {
        grid_stop(&main_data, 0);
    }
    if (shown && is_table(shown))
    {
        keep_widths();
    }
    result_free(answer);
    answer = NULL;
    *asked = 0;
    if (t != shown)
    {
        sort_by = -2;
        sort_down = 0;
        *look = 0;
        ctl_set_text(&main_look, "");
    }
    shown = t;
    make_view();
    show_grid();
    grid_goto(&main_data, 0, 0);
    show_what();
    chart_again();
}

void show_answer(RESULT *r, const char *name, const char *sql)
{
    char b[NAMELEN + 1], *s = strdup(sql);
    free(asked_sql);
    asked_sql = s;
    if (shown)
    {
        keep_widths();
    }
    strcpy(b, name);                            /* it may be the old one */
    if (grid_typed(&main_data))
    {
        grid_stop(&main_data, 0);
    }
    result_free(answer);
    shown = NULL;
    make_view();
    answer = r;
    strcpy(asked, b);
    *look = 0;
    ctl_set_text(&main_look, "");
    show_grid();
    grid_goto(&main_data, 0, 0);
    show_what();
    chart_again();
}

int show_query(int n)
{
    RESULT *r;
    graf_mouse(BUSYBEE, NULL);
    r = sql_run(queries[n].sql);
    graf_mouse(ARROW, NULL);
    if (!r)
    {
        return 0;
    }
    if (r->changed >= 0)                        /* it was no SELECT */
    {
        result_free(r);
        after_change();
        return 1;
    }
    show_answer(r, queries[n].name, queries[n].sql);
    return 1;
}

void show_all(void)
{
    int row, col;
    grid_where(&main_data, &row, &col);
    if (answer && asked_sql)                    /* the answer is another one now */
    {
        RESULT *r = sql_run(asked_sql);
        if (r && r->changed < 0)
        {
            result_free(answer);
            answer = r;
        }
        else
        {
            result_free(r);
        }
    }
    make_view();
    show_grid();
    show_what();
    grid_goto(&main_data, row > shown_count() ? (int)shown_count() : row, col < shown_columns() ? col : 0);
    record_again();
    chart_again();
}

static long where(void)                         /* the number of the record with the cursor, or 0 */
{
    int row, col;
    grid_where(&main_data, &row, &col);
    if (row < 0 || row >= shown_count())
    {
        return 0;
    }
    return shown ? view[row]->id : answer->of ? answer->id[row] : 0;
}

void go_to(long id)
{
    long i;
    int row, col;
    grid_where(&main_data, &row, &col);
    for (i = 0; shown && i < nview; i++)
    {
        if (view[i]->id == id)
        {
            grid_goto(&main_data, (int)i, col < 0 ? 0 : col);
            return;
        }
    }
}

void look_for(const char *words)
{
    sprintf(look, "%.30s", words);
    if (strcmp(ctl_text(&main_look), look))
    {
        ctl_set_text(&main_look, look);
    }
    make_view();
    show_grid();
    grid_goto(&main_data, 0, 0);
}

/* ---- saving, and undoing the last change ---- */

int store(void)
{
    long size;
    char *t;
    int ok;
    keep_widths();
    if (!dirty)
    {
        return 1;
    }
    graf_mouse(BUSYBEE, NULL);
    t = base_text(&size);
    ok = t && file_write(base_path, t, size);
    free(t);
    graf_mouse(ARROW, NULL);
    if (ok)
    {
        dirty = 0;
        failed = 0;
    }
    return ok;
}

static void store_or_say(void)
{
    if (!store() && !failed)
    {
        failed = 1;
        app_say("The database can't be written. Is the disk full or write-protected? It is still in memory: File > Save now tries again.");
    }
}

static void on_time(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    app_every(0, NULL);
    store_or_say();
}

static void soon(void)
{
    dirty = 1;
    app_every(3000, on_time);                   /* once for several changes in a row */
}

void changed(void)
{
    soon();
    show_all();
}

int is_table(const TABLE *t)
{
    int i;
    for (i = 0; i < ntables; i++)
    {
        if (tables[i] == t)
        {
            return 1;
        }
    }
    return 0;
}

/* a statement has changed records, or even whole tables */
void after_change(void)
{
    no_undo();
    record_close();
    if (shown && !is_table(shown))
    {
        shown = NULL;
    }
    form_close(&frm_design);
    changed();
    ask_again();
}

void no_undo(void)
{
    if (undo.t)
    {
        if (undo.r && is_table(undo.t))
        {
            row_free(undo.t, undo.r);
        }
        undo.t = NULL;
        undo.r = NULL;
    }
}

void keep_undo(TABLE *t, const ROW *r, long id)
{
    no_undo();
    undo.r = r ? row_copy(t, r) : NULL;
    undo.t = r && !undo.r ? NULL : t;
    undo.id = id;
}

/* the last one again undoes the undoing */
void m_undo(FORM *f, CONTROL *c)
{
    TABLE *t = undo.t;
    ROW *r = undo.r, *now;
    long id = undo.id;
    (void)f;
    (void)c;
    if (!t)
    {
        return;
    }
    now = row_find(t, id);
    undo.t = NULL;
    undo.r = NULL;
    keep_undo(t, now, id);
    if (!r)
    {
        row_drop(t, id);
    }
    else if (!row_put(t, r))
    {
        row_free(t, r);
        no_undo();
        app_say(why);
    }
    if (shown != t)
    {
        show_table(t);
    }
    changed();
    go_to(id);
}

int delete_record(TABLE *t, long id, int ask)
{
    char b[200], n[LONGEST + 1];
    ROW *r = row_find(t, id);
    long k;
    if (!r)
    {
        return 0;
    }
    k = links_to(t, id);
    if (k && ask)                               /* without links it can be undone, and needs no question */
    {
        sprintf(b, k == 1 ? "One record leads to %.40s, and would lose its link. Delete it?" : "%.40s: %ld records lead to it, and would lose their links. Delete it?", row_title(t, r, n), k);
        if (!app_yes(b))
        {
            return 0;
        }
    }
    keep_undo(t, r, id);
    row_drop(t, id);
    changed();
    return 1;
}

/* ---- the grid ---- */

static void get_cell(CONTROL *c, int row, int col, GRIDCELL *g)
{
    int n = shown_columns();
    (void)c;
    if (col >= n)
    {
        *g->text = 0;
        return;
    }
    if (row < 0 && col >= 0)
    {
        sprintf(g->text, "%s%s", shown_name(col), shown && sort_by == col ? sort_down ? " \x02" : " \x01" : "");
        g->align = GRID_LEFT;
        return;
    }
    if (col < 0)
    {
        if (row >= 0 && shown && row == nview)
        {
            strcpy(g->text, "*");
        }
        return;
    }
    if (row >= shown_count())
    {
        *g->text = 0;
        return;
    }
    shown_cell(row, col, g->text);
    if (!shown)
    {
        g->align = answer->right[col] ? GRID_RIGHT : GRID_LEFT;
        return;
    }
    switch (shown->f[col].type)
    {
        case T_NUMBER:
        case T_MONEY: g->align = GRID_RIGHT; break;
        case T_YESNO: g->align = GRID_CENTRE; break;
        case T_FORMULA:
            g->align = strspn(g->text, "0123456789.-") == strlen(g->text) && strlen(g->text) != 10 ? GRID_RIGHT : GRID_LEFT;
            g->color = app_colours >= 16 ? DARK_GREY : BLACK;
            break;
        case T_LINK: g->color = app_colours >= 16 ? BLUE : BLACK; break;
    }
    if (!*g->text && shown->f[col].flags & FF_NEEDED)
    {
        g->paper = app_colours >= 4 ? RED : g->paper;
    }
}

static int put_cell(CONTROL *c, int row, int col, const char *s)
{
    ROW *r;
    int fresh = row >= nview;
    if (!shown || col < 0 || col >= shown->nf)
    {
        return 1;
    }
    if (fresh && !*s)
    {
        return 1;
    }
    r = fresh ? row_new(shown) : view[row];
    if (!r)
    {
        app_say(why);
        return 1;
    }
    if (!fresh)
    {
        char out[LONGEST + 1];
        if (!cell_make(shown, col, s, r->id, out))
        {
            app_say(why);
            return 0;
        }
    }
    keep_undo(shown, fresh ? NULL : r, r->id);
    if (!cell_set(shown, r, col, s))
    {
        no_undo();
        if (fresh)
        {
            row_drop(shown, r->id);
        }
        app_say(why);
        return 0;
    }
    if (fresh)
    {
        ROW **q = realloc(view, (shown->n + 1) * sizeof *view);
        if (q)
        {
            view = q;
            view[nview++] = r;
        }
        grid_size(c, (int)nview + 1, shown->nf);
        show_what();
    }
    ctl_redraw(c);                              /* formulas and links may be others */
    soon();
    status();
    buttons();
    record_again();
    chart_again();
    return 1;
}

void on_cell(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
}

/* only for answers: in tables a double click changes the cell */
void on_data_open(FORM *f, CONTROL *c)
{
    m_record(f, c);
}

void on_what(FORM *f, CONTROL *c)
{
    long row = ctl_value(c), n;
    (void)f;
    if (row < 0)
    {
        return;
    }
    n = table_tag(c, (int)row);
    if (n < 1000)
    {
        if (tables[n] != shown)
        {
            show_table(tables[n]);
        }
    }
    else if (!show_query((int)n - 1000))
    {
        app_say(why);
    }
}

void on_what_open(FORM *f, CONTROL *c)
{
    if (shown)
    {
        m_design(f, c);
    }
    else if (*asked)
    {
        m_change(f, c);
    }
}

void on_look(FORM *f, CONTROL *c)
{
    (void)f;
    if (shown)
    {
        look_for(ctl_text(c));
    }
}

void on_main_key(FORM *f, CONTROL *c)
{
    int k = f->keycode & 255;
    (void)c;
    if (k == 27 && !grid_typed(&main_data) && *look)
    {
        look_for("");
        f->keycode = 0;
    }
}

void on_bar(FORM *f, CONTROL *c)
{
    static const HANDLER does[] = { m_new, m_record, m_delete, m_undo, NULL, m_sort, NULL, m_table, m_design, m_query, NULL, m_report, m_chart };
    int i = (int)ctl_value(c);
    if (i >= 0 && i < 13 && does[i])
    {
        does[i](f, c);
    }
}

/* ---- the menus ---- */

void m_new(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (shown)
    {
        record_show(shown, 0);
    }
}

void m_record(FORM *f, CONTROL *c)
{
    long id = where();
    (void)f;
    (void)c;
    if (shown || id)
    {
        record_show(shown ? shown : answer->of, id);
    }
}

void m_delete(FORM *f, CONTROL *c)
{
    long id = where();
    (void)f;
    (void)c;
    if (id)
    {
        delete_record(shown ? shown : answer->of, id, 1);
    }
}

void m_find(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    form_show(&frm_main);
    ctl_focus(&main_look);
}

void m_sort(FORM *f, CONTROL *c)
{
    int row, col;
    long id = where();
    (void)f;
    (void)c;
    if (!shown)
    {
        return;
    }
    grid_where(&main_data, &row, &col);
    sort_down = sort_by == col && !sort_down;
    sort_by = col;
    graf_mouse(BUSYBEE, NULL);
    make_view();
    graf_mouse(ARROW, NULL);
    show_grid();
    go_to(id);
}

void m_table(FORM *f, CONTROL *c)
{
    char b[NAMELEN + 1] = "";
    TABLE *t;
    (void)f;
    (void)c;
    if (!app_ask("What shall the new table be called?", b, sizeof b))
    {
        return;
    }
    t = table_new(b);
    if (!t || field_new(t, "Name", T_TEXT, NULL, 0) < 0)
    {
        app_say(why);
        return;
    }
    soon();
    show_table(t);
    design_show(t);
}

void m_design(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (shown)
    {
        design_show(shown);
    }
}

void m_drop(FORM *f, CONTROL *c)
{
    char b[140];
    (void)f;
    (void)c;
    if (!shown && !*asked)
    {
        return;
    }
    sprintf(b, shown ? "Delete the table %s with its %ld records? This can't be undone." : "Delete the question %s?", shown_title(), shown ? shown->n : 0);
    if (!app_yes(b))
    {
        return;
    }
    if (shown)
    {
        TABLE *t = shown;
        show_table(NULL);
        no_undo();
        record_close();
        form_close(&frm_design);
        table_drop(t);
    }
    else
    {
        query_drop(query_named(asked));
        show_table(NULL);
    }
    changed();
    ask_again();
}

void m_query(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    ask_show(-1);
}

void m_change(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (*asked)
    {
        ask_show(query_named(asked));
    }
}

void m_chart(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    chart_show();
}

/* ---- files ---- */

static void name_base(const char *path)
{
    char b[70];
    sprintf(base_path, "%.139s", path);
    sprintf(b, "Debase - %.50s", file_name(path));
    form_title(&frm_main, b);
    set_setting_text("base", base_path);
}

static int leave_base(void)
{
    return record_store() && (store() || app_yes("The database can't be written. Go on, and lose what was changed?"));
}

/* before another one comes in */
static void put_away(void)
{
    show_table(NULL);
    record_close();
    form_close(&frm_design);
    no_undo();
}

static void first_table(void)
{
    show_table(ntables ? tables[0] : NULL);
    ask_again();
}

int bring(const char *path, int say)
{
    char b[200], name[NAMELEN + 1], *t;
    const char *e = strrchr(path, '.');
    TABLE *to = NULL;
    long n;
    int i;
    if (!e || (stricmp(e, ".CSV") && stricmp(e, ".TXT")))
    {
        t = file_read(path, NULL);              /* look before the old one goes */
        i = t && !strncmp(t, "DEBASE", 6);
        free(t);
        if (!i)
        {
            complain("%s is not a database of Debase, or can't be read.", file_name(path));
        }
        else if (say ? leave_base() : store())
        {
            put_away();
            if (base_load(path))
            {
                name_base(path);
                app_recent(path);
                first_table();
                return ntables;
            }
            name_base("NEW.DEB");
            first_table();
        }
        else
        {
            return -1;
        }
        if (say)
        {
            app_say(why);
        }
        return -1;
    }
    sprintf(name, "%.*s", (int)(e - file_name(path)) > NAMELEN ? NAMELEN : (int)(e - file_name(path)), file_name(path));
    for (i = 1; name[i]; i++)
    {
        name[i] = tolower((unsigned char)name[i]);
    }
    if (!name_ok(name))
    {
        strcpy(name, "Table");
    }
    to = table_named(name);                     /* into the one of that name, or a new one */
    graf_mouse(BUSYBEE, NULL);
    t = file_read(path, NULL);
    n = t ? csv_import(t, &to, name) : (long)complain("%s can't be read.", file_name(path)) - 1;
    free(t);
    graf_mouse(ARROW, NULL);
    if (n >= 0)
    {
        no_undo();
        record_close();
        show_table(to);
        changed();
        ask_again();
    }
    if (say)
    {
        sprintf(b, "%ld records were added to the table %s.", n, name);
        app_say(n < 0 ? why : b);
    }
    return n < 0 ? -1 : (int)n;
}

char *shown_csv(long *size)
{
    if (!shown && !answer)
    {
        complain("Nothing is shown.", NULL);
        return NULL;
    }
    return shown ? csv_of_table(shown, view, nview, size) : csv_of_result(answer, size);
}

/* a file, or the clipboard's one of that kind if path is NULL */
int write_text(const char *path, const char *kind, const char *b, long size)
{
    char p[150];
    int ok;
    if (!path)
    {
        clip_clear();
        path = clip_path(kind, p);
    }
    ok = b && file_write(path, b, size);
    if (ok)
    {
        share_changed(path);
    }
    return ok;
}

static void given(const char *path)
{
    if (stricmp(path, base_path) && (strchr(path, '\\') || stricmp(path, file_name(base_path))))
    {
        bring(path, 1);
    }
}

static void import_text(char *t)
{
    TABLE *to = shown;
    long n;
    if (to)                                     /* only if the columns are those of this table */
    {
        char *u = strdup(t);
        n = u ? csv_import(u, &to, NULL) : -1;
        free(u);
        if (n >= 0)
        {
            no_undo();
            changed();
            return;
        }
        to = NULL;
    }
    n = csv_import(t, &to, table_named("Pasted") ? "Pasted 2" : "Pasted");
    if (n < 0)
    {
        app_say(why);
        return;
    }
    show_table(to);
    changed();
}

void on_drop(FORM *f, CONTROL *c)
{
    const char *s = drop_text();
    char p[140];
    (void)f;
    (void)c;
    if (*drop_kind() == '.')
    {
        char *t = strdup(s);
        if (t)
        {
            import_text(t);
        }
        free(t);
        return;
    }
    while (*s)
    {
        int n = strcspn(s, "\n");
        if (n < 139)
        {
            sprintf(p, "%.*s", n, s);
            given(p);
        }
        s += n;
        s += *s == '\n';
    }
}

void m_copy(FORM *f, CONTROL *c)
{
    long size;
    char *b = shown_csv(&size);
    (void)f;
    (void)c;
    if (!b || !clip_clear() || !clip_put("CSV", b, size) || !clip_put("TXT", b, size))
    {
        app_say("The clipboard can't be written.");
    }
    free(b);
}

void m_paste(FORM *f, CONTROL *c)
{
    char *b = clip_get("CSV", NULL);
    (void)f;
    (void)c;
    b = b ? b : clip_get("TXT", NULL);
    if (b)
    {
        import_text(b);
    }
    free(b);
}

void m_open(FORM *f, CONTROL *c)
{
    char p[140];
    (void)f;
    (void)c;
    strcpy(p, base_path);
    if (!file_pick(p, "Another database: one that is there, or a new name", "*.DEB") || !*file_name(p))
    {
        return;
    }
    if (!strchr(file_name(p), '.'))
    {
        strcat(p, ".DEB");
    }
    if (file_exists(p))
    {
        bring(p, 1);
    }
    else if (leave_base())
    {
        put_away();
        base_clear();
        name_base(p);
        dirty = 1;
        store_or_say();
        app_recent(p);
        first_table();
    }
}

void m_save(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    failed = 0;
    dirty = 1;
    store_or_say();
}

void m_import(FORM *f, CONTROL *c)
{
    static char p[140];
    (void)f;
    (void)c;
    if (file_pick(p, "A table with the names of its columns in the first line", "*.CSV") && *file_name(p))
    {
        bring(p, 1);
    }
}

void m_export(FORM *f, CONTROL *c)
{
    char p[140], *b;
    long size;
    (void)f;
    (void)c;
    sprintf(p, "%.8s.CSV", shown_title());
    if (!file_pick(p, "Write what is shown as a table", "*.CSV") || !*file_name(p) || (file_exists(p) && !app_yes("This file is there already. Replace it?")))
    {
        return;
    }
    b = shown_csv(&size);
    if (!write_text(p, "CSV", b, size))
    {
        app_say("The file can't be written.");
    }
    free(b);
}

void m_sheet(FORM *f, CONTROL *c)
{
    char p[150], *b;
    long size;
    (void)f;
    (void)c;
    b = shown_csv(&size);
    if (!write_text(NULL, "CSV", b, size))
    {
        app_say("There is no clipboard to put it in.");
    }
    else if (!share_open("FSHEET", clip_path("CSV", p)))
    {
        app_say("FSheet was not found in the folder of programs. The table is in the clipboard now.");
    }
    free(b);
}

static const char *const sample[] =
{
    "CREATE TABLE Customers (Name TEXT NEEDED UNIQUE, Town TEXT, Telephone TEXT, Since DATE, Newsletter YESNO)",
    "CREATE TABLE Products (Name TEXT NEEDED UNIQUE, Kind CHOICE('Game;Book;Hardware;Music'), Price MONEY, Stock NUMBER)",
    "CREATE TABLE Orders (Number TEXT NEEDED UNIQUE, Customer LINK(Customers) NEEDED, Ordered DATE, Paid YESNO)",
    "CREATE TABLE Items (\"Order\" LINK(Orders) NEEDED, Product LINK(Products) NEEDED, Pieces NUMBER, Amount FORMULA('Pieces * Product.Price'))",
    "INSERT INTO Customers VALUES ('Ann Smith','Glasgow','0141 496 0100','2024-01-05',yes),('Bob Jones','Leeds','0113 496 0101','2025-04-03',no),('Clyde Boats','Glasgow','0141 496 0102','2023-08-15',yes),"
    "('Dora Miller','York','01904 960 103','2026-02-11',no),('Ewan Reid','Perth','01738 960 104','2026-06-30',yes)",
    "INSERT INTO Products VALUES ('Star Puzzle','Game',14.99,12),('Night Train','Game',19.99,4),('Learning C','Book',24.5,7),('The GEM Handbook','Book',29,2),('Null Modem Cable','Hardware',5.25,40),"
    "('Mouse Mat','Hardware',3.5,25),('Chip Tunes','Music',8.99,15)",
    "INSERT INTO Orders VALUES ('26-001','Ann Smith',TODAY()-80,yes),('26-002','Bob Jones',TODAY()-64,yes),('26-003','Clyde Boats',TODAY()-49,yes),('26-004','Ann Smith',TODAY()-31,yes),"
    "('26-005','Dora Miller',TODAY()-22,no),('26-006','Clyde Boats',TODAY()-9,no),('26-007','Ann Smith',TODAY()-2,no)",
    "INSERT INTO Items VALUES ('26-001','Star Puzzle',1),('26-001','Mouse Mat',2),('26-002','Learning C',1),('26-003','Null Modem Cable',6),('26-003','The GEM Handbook',1),('26-004','Chip Tunes',2),"
    "('26-005','Night Train',1),('26-005','Mouse Mat',1),('26-006','Null Modem Cable',4),('26-006','Learning C',2),('26-007','Night Train',1),('26-007','The GEM Handbook',1)"
};
static const char *const sample_queries[] =
{
    "Sales by customer", "SELECT \"Order\".Customer AS Customer, COUNT(*) AS Items, SUM(Amount) AS Total FROM Items GROUP BY Customer ORDER BY Total DESC",
    "Sales by month", "SELECT MONTHOF(\"Order\".Ordered) AS Month, SUM(Amount) AS Total FROM Items GROUP BY Month",
    "Not paid", "SELECT Number, Customer, Customer.Telephone, Ordered, TODAY() - Ordered AS Days FROM Orders WHERE NOT Paid ORDER BY Ordered",
    "To be ordered", "SELECT Name, Kind, Stock FROM Products WHERE Stock < 5 ORDER BY Stock"
};

/* in a file of its own */
void m_sample(FORM *f, CONTROL *c)
{
    char p[150];
    int i;
    (void)f;
    (void)c;
    if (!leave_base())
    {
        return;
    }
    strcpy(p, base_path);
    strcpy((char *)file_name(p), "SAMPLE.DEB");
    put_away();
    base_clear();
    for (i = 0; i < 8; i++)
    {
        RESULT *r = sql_run(sample[i]);
        if (!r)
        {
            app_say(why);
            break;
        }
        result_free(r);
    }
    for (i = 0; i < 8; i += 2)
    {
        query_put(sample_queries[i], sample_queries[i + 1]);
    }
    name_base(p);
    dirty = 1;
    store_or_say();
    first_table();
}

void m_quit(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if ((!grid_typed(&main_data) || grid_stop(&main_data, 1)) && leave_base())
    {
        dirty = 0;
        app_quit();
    }
}

void on_main_close(FORM *f, CONTROL *c)
{
    m_quit(f, c);
}

void on_main_done(FORM *f, CONTROL *c)          /* also when the system ends us */
{
    (void)f;
    (void)c;
    if (dirty)
    {
        store();
    }
}

/* ---- the start ---- */

void start(void)
{
    char p[140];
    sprintf(p, "%c:", 'A' + Dgetdrv());
    Dgetpath(p + 2, 0);
    if (p[strlen(p) - 1] != '\\')
    {
        strcat(p, "\\");
    }
    strcat(p, "DEBASE.DEB");
    strcpy(p, setting_text("base", p));
    if (file_exists(p) && !base_load(p))
    {
        app_say(why);
        strcpy((char *)file_name(p), "NEW.DEB");
    }
    if (!setting_text("window main", NULL))
    {
        GRECT r;
        wind_rect(0, WF_WORKXYWH, &r);
        form_place(&frm_main, r.x, r.y, r.w > 640 ? 640 : r.w, r.h > 400 ? 340 : r.h);
    }
    grid_source(&main_data, get_cell, put_cell);
    form_show(&frm_main);
    name_base(p);
    first_table();
    ctl_focus(&main_data);
    share_files(given);
    port_open();
}
