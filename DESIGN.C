/* Debase: the fields of a table.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "DEBASE.H"

static TABLE *table;
static int now;                                 /* the field in the boxes; -1: a new one */

static int half(void)
{
    return design_extra.max;
}

/* what is needed for this kind */
static void ask_for(int kind)
{
    static const char *const what[T_KINDS] = { "", "", "", "", "", "Choices, with ; between them:", "It leads to the table:", "Formula, such as price * 1.2:" };
    int two = kind == T_CHOICE || kind == T_FORMULA;
    ctl_set_text(&design_l4, what[kind]);
    ctl_hide(&design_extra, !two);
    ctl_hide(&design_extra2, !two);
    ctl_hide(&design_target, kind != T_LINK);
    ctl_enable(&design_needed, kind != T_FORMULA);
    ctl_enable(&design_unique, kind != T_FORMULA && kind != T_YESNO);
}

static void targets(const char *name)
{
    char b[MAXTABLES * (NAMELEN + 1) + 1];
    int i, row = 0;
    *b = 0;
    for (i = 0; i < ntables; i++)
    {
        strcat(strcat(b, i ? "\n" : ""), tables[i]->name);
        row = name && !stricmp(name, tables[i]->name) ? i : row;
    }
    ctl_set_text(&design_target, b);
    ctl_set(&design_target, row);
}

static void boxes(int n)
{
    const FIELD *f = n >= 0 && n < table->nf ? &table->f[n] : NULL;
    const char *x = f && f->extra && f->type != T_LINK ? f->extra : "";
    char b[LONGEST + 1];
    int k = strlen(x), i;
    now = f ? n : -1;
    ctl_set_text(&design_field, f ? f->name : "");
    ctl_set(&design_kind, f ? f->type : T_TEXT);
    i = k > half() ? half() : k;
    sprintf(b, "%.*s", i, x);
    ctl_set_text(&design_extra, b);
    ctl_set_text(&design_extra2, x + i);
    targets(f ? f->extra : NULL);
    ctl_set(&design_needed, f && f->flags & FF_NEEDED ? 1 : 0);
    ctl_set(&design_unique, f && f->flags & FF_UNIQUE ? 1 : 0);
    ask_for(f ? f->type : T_TEXT);
    ctl_enable(&design_up, f && n > 0);
    ctl_enable(&design_down, f && n < table->nf - 1);
    ctl_enable(&design_delete, f && table->nf > 1);
}

static void fill(int row)
{
    char b[140];
    int i;
    table_clear(&design_list);
    for (i = 0; i < table->nf; i++)
    {
        const FIELD *f = &table->f[i];
        sprintf(b, "%s\t%s\t%s%s%.60s", f->name, type_names[f->type], f->flags & FF_NEEDED ? "needed " : "", f->flags & FF_UNIQUE ? "once " : "", f->extra ? f->extra : "");
        table_add(&design_list, b, BLACK, i);
    }
    ctl_set(&design_list, row);
    ctl_redraw(&design_list);
    ctl_set_text(&design_name, table->name);
    boxes(row);
}

void design_show(TABLE *t)
{
    if (!record_store())
    {
        return;
    }
    table = t;
    fill(0);
    form_show(&frm_design);
    ctl_focus(&design_field);
}

void design_again(void)
{
    if (frm_design.win)
    {
        fill(0);
    }
}

/* before the fields change: what depends on them goes */
static int begin(void)
{
    if (!record_store())
    {
        return 0;
    }
    record_close();
    no_undo();
    return 1;
}

static void end(int row)
{
    if (shown == table)
    {
        show_table(table);
    }
    changed();
    ask_again();
    fill(row);
}

void on_design_list(FORM *f, CONTROL *c)
{
    (void)f;
    if (ctl_value(c) >= 0)
    {
        boxes((int)table_tag(c, (int)ctl_value(c)));
    }
}

void on_kind(FORM *f, CONTROL *c)
{
    (void)f;
    ask_for((int)ctl_value(c));
}

void on_rename(FORM *f, CONTROL *c)
{
    char b[NAMELEN + 1];
    (void)f;
    (void)c;
    sprintf(b, "%.24s", ctl_text(&design_name));
    if (begin())
    {
        if (!table_rename(table, b))
        {
            app_say(why);
            return;
        }
        end(now < 0 ? 0 : now);
    }
}

void on_keep(FORM *f, CONTROL *c)
{
    char x[LONGEST + 1], name[NAMELEN + 1];
    int kind = (int)ctl_value(&design_kind), flags, n, row = now;
    (void)f;
    (void)c;
    sprintf(name, "%.24s", ctl_text(&design_field));
    if (kind == T_LINK)
    {
        ctl_line(&design_target, x, sizeof x);
    }
    else
    {
        const char *a = ctl_text(&design_extra);
        sprintf(x, "%s%s", a, "");              /* an edit field may cut a space at the end of the first line */
        if (*ctl_text(&design_extra2) && strlen(a) < half() && kind == T_FORMULA)
        {
            strcat(x, " ");
        }
        strcat(x, ctl_text(&design_extra2));
    }
    if (kind < T_CHOICE)
    {
        *x = 0;
    }
    flags = kind == T_FORMULA ? 0 : (ctl_value(&design_needed) ? FF_NEEDED : 0) | (ctl_value(&design_unique) ? FF_UNIQUE : 0);
    if (row >= 0 && kind != table->f[row].type && kind != T_TEXT && table->f[row].type != T_FORMULA && table->n && !app_yes("What does not fit the other kind will be lost. Go on?"))
    {
        return;
    }
    if (!begin())
    {
        return;
    }
    if (row < 0)
    {
        if (kind == T_FORMULA && !formula_check(table, x))
        {
            app_say(why);
            return;
        }
        row = field_new(table, name, kind, x, flags);
        n = row < 0 ? -1 : 0;
    }
    else
    {
        n = field_change(table, row, name, kind, x, flags);
    }
    if (n < 0)
    {
        app_say(why);
        return;
    }
    end(row);
    if (n)
    {
        sprintf(x, n == 1 ? "One value did not fit, and is empty now." : "%d values did not fit, and are empty now.", n);
        app_say(x);
    }
}

void on_field_add(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    ctl_set(&design_list, -1);
    ctl_redraw(&design_list);
    boxes(-1);
    ctl_focus(&design_field);
}

void on_field_up(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (now > 0 && begin())
    {
        field_move(table, now, now - 1);
        end(now - 1);
    }
}

void on_field_down(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (now >= 0 && now < table->nf - 1 && begin())
    {
        field_move(table, now, now + 1);
        end(now + 1);
    }
}

void on_field_delete(FORM *f, CONTROL *c)
{
    char b[120];
    (void)f;
    (void)c;
    if (now < 0 || table->nf < 2)
    {
        return;
    }
    sprintf(b, "Delete the field %s, and what is in it? This can't be undone.", table->f[now].name);
    if ((table->n == 0 || app_yes(b)) && begin())
    {
        field_drop(table, now);
        end(now ? now - 1 : 0);
    }
}
