/* Debase, a relational database for the Atari: what its windows share.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#ifndef DEBASE_H
#define DEBASE_H
#include "FORMS.H"
#include "BASE.H"
#include <formlow.h>
#include <chart.h>
#include <date.h>
#include <draw.h>
#include <drag.h>
#include <easy.h>
#include <folder.h>
#include <grid.h>
#include <share.h>
#include <table.h>
#include <toolbar.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- MAIN.C ---- */
extern char base_path[140];
extern TABLE *shown;                            /* the table in the window; NULL: an answer, or nothing */
extern RESULT *answer;                          /* the answer in the window */
extern char asked[NAMELEN + 1];                 /* the name of its question, or "" */
void  show_table(TABLE *t);
extern char *asked_sql;                         /* what was asked */
void  show_answer(RESULT *r, const char *name, const char *sql);        /* the window keeps r, and frees it */
int   show_query(int n);                        /* 0: why */
void  show_what(void);                          /* the list of tables and questions */
void  show_all(void);                           /* the records, and what the other windows show */
void  changed(void);                            /* something is different: shows it, and saves it in a moment */
void  go_to(long id);                           /* a record of the table that is shown */
void  look_for(const char *words);
void  keep_undo(TABLE *t, const ROW *r, long id);              /* before a change: r is how the record was, NULL if it is new */
void  no_undo(void);
int   is_table(const TABLE *t);                 /* is it still there? */
void  after_change(void);                       /* SQL has changed something */
int   delete_record(TABLE *t, long id, int ask);
int   store(void);
int   bring(const char *path, int say);
char *shown_csv(long *size);                    /* what the window shows */
long  shown_count(void);                        /* its lines */
int   shown_columns(void);
const char *shown_name(int col);
int   shown_right(int col);                     /* a column of numbers? */
char *shown_cell(long row, int col, char *b);
const char *shown_title(void);
int   write_text(const char *path, const char *kind, const char *b, long size);

/* ---- RECORD.C ---- */
void record_show(TABLE *t, long id);            /* 0: a new one */
void record_again(void);
void record_close(void);                        /* the tables are about to change */
int  record_store(void);                        /* 0: something in it is wrong, and it stays */

/* ---- DESIGN.C ---- */
void design_show(TABLE *t);
void design_again(void);

/* ---- ASK.C ---- */
void ask_show(int query);                       /* -1: a new one */
void ask_again(void);

/* ---- REPORT.C ---- */
char *report_make(const char *title, int group, int sums, int lines, long *size);
char *letters_make(const char *pattern, long *size);
int  chart_file(int bars, const char *path);
void chart_show(void);
void chart_again(void);

/* ---- PORT.C ---- */
void port_open(void);
#endif
