/* Debase, a relational database for the Atari: tables, and questions to them. Nothing in BASE.C, FILES.C and SQL.C draws.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#ifndef BASE_H
#define BASE_H
#include <stddef.h>

enum { NAMELEN = 24, MAXFIELDS = 30, MAXTABLES = 30, MAXQUERIES = 40, LONGEST = 250, SQL_MOST = 800 };
/* what a field holds. Cells are texts, and empty ones NULL: a number as 12.5, money 12.50, a day 2026-12-25, yes 1, and a link the number of a record in another table.
 * A formula has no cells: it is worked out when somebody looks */
enum { T_TEXT, T_NUMBER, T_MONEY, T_DATE, T_YESNO, T_CHOICE, T_LINK, T_FORMULA, T_KINDS };
enum { FF_NEEDED = 1, FF_UNIQUE = 2 };
typedef struct FIELD
{
    char name[NAMELEN + 1];
    short type, flags, width;                   /* width: in letters, on the screen */
    char *extra;                                /* choices: "red;green"; the linked table; the formula */
    struct NODE *calc;                          /* the formula, once it was looked at */
} FIELD;
typedef struct ROW
{
    long id;                                    /* never given twice; rows are in this order */
    char *v[1];
} ROW;
typedef struct TABLE
{
    char name[NAMELEN + 1];
    int nf;
    FIELD f[MAXFIELDS];
    ROW **row;
    long n, room, next;
} TABLE;
typedef struct QUERY
{
    char name[NAMELEN + 1];
    char *sql;
} QUERY;

extern TABLE *tables[MAXTABLES];
extern int ntables;
extern QUERY queries[MAXQUERIES];
extern int nqueries;
extern int dirty;
extern char why[130];                           /* what was wrong, after a routine gave 0, -1 or NULL */

void  base_clear(void);
int   complain(const char *text, const char *about);           /* writes why; text has a %s for about. Always 0 */
int   name_ok(const char *name);
TABLE *table_named(const char *name);
TABLE *table_new(const char *name);
int   table_rename(TABLE *t, const char *name);                /* also in the links to it */
void  table_drop(TABLE *t);
int   field_named(TABLE *t, const char *name);                 /* -1: none */
int   field_new(TABLE *t, const char *name, int type, const char *extra, int flags);          /* its number, or -1 */
int   field_change(TABLE *t, int n, const char *name, int type, const char *extra, int flags); /* what is in it is converted. How many cells were lost, or -1 */
void  field_drop(TABLE *t, int n);
void  field_move(TABLE *t, int from, int to);
void  formulas_again(void);                     /* tables or fields have other names */
TABLE *link_table(const FIELD *f);              /* where a link leads, or NULL */

ROW  *row_new(TABLE *t);
ROW  *row_copy(TABLE *t, const ROW *r);         /* one that belongs to nobody, for undo */
void  row_free(TABLE *t, ROW *r);
int   row_put(TABLE *t, ROW *r);                /* takes such a one into the table, in the place of one with the same number if there is one */
long  row_index(TABLE *t, long id);             /* -1: none */
ROW  *row_find(TABLE *t, long id);
void  row_drop(TABLE *t, long id);              /* links to it are emptied */
long  links_to(TABLE *t, long id);              /* how many records point to it */

int   cell_make(TABLE *t, int f, const char *typed, long id, char *out);       /* what is typed as it is kept, in LONGEST + 1 letters. 0: it does not fit the field (why). id: the record, which may keep what is unique */
int   cell_set(TABLE *t, ROW *r, int f, const char *typed);    /* the same, and into the record */
char *cell_show(TABLE *t, const ROW *r, int f, char *b);       /* for people: the name instead of a link. LONGEST + 1 letters */
char *row_title(TABLE *t, const ROW *r, char *b);
const char *row_lacks(TABLE *t, const ROW *r);  /* the name of a needed field that is empty, or NULL */
int   has_words(TABLE *t, const ROW *r, const char *words);    /* all of them, anywhere */
int   letters_in(const char *hay, const char *needle);
extern const char *const type_names[T_KINDS];

int   query_named(const char *name);
int   query_put(const char *name, const char *sql);
void  query_drop(int n);

/* ---- FILES.C ---- */
int   base_load(const char *path);              /* 0: why */
char *base_text(long *size);
char *csv_of_table(TABLE *t, ROW **rows, long n, long *size);  /* rows NULL: all */
struct RESULT;
char *csv_of_result(struct RESULT *r, long *size);
long  csv_import(char *text, TABLE **t, const char *name);     /* into *t, or a new table with that name. How many records, or -1. The text is changed */

/* ---- SQL.C ---- */
typedef struct RESULT
{
    int nc;
    char name[MAXFIELDS][NAMELEN + 1];
    short right[MAXFIELDS], width[MAXFIELDS];
    long n, room;
    char ***row;                                /* each is one block of memory */
    long *id;
    TABLE *of;                                  /* if each line is a record of this table, id has its numbers */
    long changed;                               /* by INSERT, UPDATE and so on; -1: it was a SELECT */
} RESULT;
RESULT *sql_run(const char *sql);               /* one statement, or several with ; between them: the last one's. NULL: why */
void  result_free(RESULT *r);
void  sql_name(const char *name, char *b);      /* with "" around it if it needs them */
int   formula_check(TABLE *t, const char *text);               /* 1: fine */
int   formula_value(TABLE *t, const ROW *r, int f, char *b);   /* 1: a number, 0: a text */
void  node_free(struct NODE *n);
#endif
