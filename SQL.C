/* Debase: questions in SQL, and formulas.
 *   SELECT [DISTINCT] what [AS name], ... FROM table [name] [[LEFT] JOIN table [name] [ON condition]] ... [WHERE condition]
 *          [GROUP BY what, ...] [HAVING condition] [ORDER BY what [DESC], ...] [LIMIT number]
 *   INSERT INTO table [(field, ...)] VALUES (what, ...), ...      UPDATE table SET field = what, ... [WHERE condition]      DELETE FROM table [WHERE condition]
 *   CREATE TABLE table (field kind [NEEDED] [UNIQUE], ...)        DROP TABLE table
 * A JOIN without ON follows the link between the two tables, and customer.town goes through a link without any JOIN.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "BASE.H"
#include <date.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { V_NONE, V_NUM, V_STR, V_LINK };          /* a link is a number, and the name of the record in its table */
typedef struct VAL
{
    short k, dec;                               /* dec: digits behind the point, -1 as many as there are */
    double n;
    const char *s;
    TABLE *t;
} VAL;
enum { N_NUM = 1, N_STR, N_NULL, N_COL, N_NEG, N_NOT, N_ADD, N_SUB, N_MUL, N_DIV, N_CAT, N_EQ, N_NE, N_LT, N_LE, N_GT, N_GE, N_LIKE, N_HAS, N_IN, N_BETWEEN, N_ISNULL, N_AND, N_OR, N_FUNC, N_SUM };
enum { MOST_FROM = 8, MOST_SUMS = 16, MOST_KEYS = 8 };
typedef struct NODE
{
    short op, src, nf, f[5], sum;               /* a column: which table, and the fields on the way, -1 the number */
    struct NODE *a, *b, *next;                  /* next: the next one of a list; a: the first one of the arguments */
    char *s;                                    /* a text; the names of a column with . between them; the name of a function */
    double n;
} NODE;
typedef struct SUMS
{
    long n;
    double sum;
    VAL low, high;
    char *lows, *highs;
    short dec;
} SUMS;
typedef struct GROUP
{
    struct GROUP *next, *chain;
    char *key;
    ROW *r[MOST_FROM];
    SUMS s[MOST_SUMS];
} GROUP;
typedef struct SELECT
{
    int distinct, nitems, nfrom, ngroup, norder, nsums;
    NODE *item[MAXFIELDS];
    char name[MAXFIELDS][NAMELEN + 1];
    long from[MAXFIELDS];                       /* where it stands in the text */
    TABLE *t[MOST_FROM];
    char alias[MOST_FROM][NAMELEN + 1];
    short left[MOST_FROM], how[MOST_FROM];      /* how: 0 looks at every record, 1 by the number, 2 by a link's field */
    NODE *on[MOST_FROM], *key[MOST_FROM];
    long *head[MOST_FROM], *chain[MOST_FROM];
    TABLE *to[MOST_FROM];
    NODE *where, *having, *group[MOST_KEYS], *order[MOST_KEYS], *sum[MOST_SUMS];
    short down[MOST_KEYS], by_item[MOST_KEYS];
    long limit;
    ROW *r[MOST_FROM];                          /* where we are */
    GROUP *g, *groups, *last, *bucket[64];
    RESULT *out;
    long stop;
} SELECT;

/* ---- short-lived texts: taken back after each record ---- */

typedef struct CHUNK
{
    struct CHUNK *next;
    long used;
    char b[4000];
} CHUNK;
static CHUNK *first, *now;
static char nothing[LONGEST * 2 + 2];
static int busy;                                /* a statement is worked on */

static char *pool(long n)
{
    char *p;
    if (n > sizeof nothing - 1)
    {
        n = sizeof nothing - 1;
    }
    if (!now || now->used + n + 1 > sizeof now->b)
    {
        CHUNK *c = now ? now->next : first;
        if (!c)
        {
            c = malloc(sizeof(CHUNK));
            if (!c)
            {
                complain("There is not enough memory.", NULL);
                return nothing;
            }
            c->next = NULL;
            if (now)
            {
                now->next = c;
            }
            else
            {
                first = c;
            }
        }
        now = c;
        now->used = 0;
    }
    p = now->b + now->used;
    now->used += n + 1;
    return p;
}

static void pool_empty(void)
{
    now = first;
    if (now)
    {
        now->used = 0;
    }
}

static void pool_free(void)
{
    while (first)
    {
        CHUNK *c = first->next;
        free(first);
        first = c;
    }
    now = NULL;
}

/* ---- words ---- */

static const char *text, *at;                   /* the statement, and where we are in it */
static char word[LONGEST + 2];                  /* the next one */
static int kind;                                /* its kind: 0 the end, 'a' a name, 'q' a name in "", 'n' a number, 's' a text in '', or the sign itself */
static int begin, wrong;                        /* where it begins */
enum { LE = 'l', GE = 'g', NE = 'u', CAT = 'c' };

static void *fail(const char *s, const char *about)
{
    if (!wrong)
    {
        complain(s, about);
    }
    wrong = 1;
    kind = 0;
    return NULL;
}

static void next(void)
{
    int n = 0;
    if (wrong)
    {
        kind = 0;
        return;
    }
    for (;;)
    {
        at += strspn(at, " \t\r\n");
        if (at[0] != '-' || at[1] != '-')       /* a remark */
        {
            break;
        }
        at += strcspn(at, "\r\n");
    }
    begin = at - text;
    kind = 0;
    *word = 0;
    if (!*at)
    {
        return;
    }
    if (*at == '\'' || *at == '"')
    {
        char q = *at++;
        kind = q == '"' ? 'q' : 's';
        while (*at && (*at != q || at[1] == q))
        {
            at += *at == q;
            if (n < LONGEST)
            {
                word[n++] = *at;
            }
            at++;
        }
        word[n] = 0;
        if (!*at)
        {
            fail(q == '"' ? "A \" is missing." : "A ' is missing.", NULL);
            return;
        }
        at++;
        return;
    }
    if (isdigit((unsigned char)*at) || (*at == '.' && isdigit((unsigned char)at[1])))
    {
        kind = 'n';
        while ((isdigit((unsigned char)*at) || *at == '.') && n < 30)
        {
            word[n++] = *at++;
        }
    }
    else if (isalpha((unsigned char)*at) || *at == '_' || *at & 128)
    {
        kind = 'a';
        while ((isalnum((unsigned char)*at) || *at == '_' || *at & 128) && n < 60)
        {
            word[n++] = *at++;
        }
    }
    else
    {
        kind = *at;
        word[n++] = *at++;
        if (*at && ((kind == '<' && (*at == '=' || *at == '>')) || (kind == '>' && *at == '=') || (kind == '!' && *at == '=') || (kind == '|' && *at == '|')))
        {
            kind = kind == '|' ? CAT : kind == '>' ? GE : kind == '!' || *at == '>' ? NE : LE;
            word[n++] = *at++;
        }
    }
    word[n] = 0;
}

static int is(const char *s)
{
    return kind == 'a' && !stricmp(word, s);
}

static int take(const char *s)
{
    if (is(s))
    {
        next();
        return 1;
    }
    return 0;
}

static int sign(int c)
{
    if (kind == c)
    {
        next();
        return 1;
    }
    return 0;
}

static int need(int c)
{
    char b[4];
    if (sign(c))
    {
        return 1;
    }
    sprintf(b, "%c", c);
    fail(*word ? "A sign is missing before %s." : "Something is missing at the end.", word);
    return 0;
}

static int must(const char *s)
{
    if (take(s))
    {
        return 1;
    }
    fail("The word %s is expected.", s);
    return 0;
}

static int reserved(void)
{
    static const char *const words[] = { "FROM", "WHERE", "GROUP", "HAVING", "ORDER", "LIMIT", "JOIN", "LEFT", "INNER", "ON", "AS", "AND", "OR", "NOT", "DESC", "ASC", "SET", "VALUES", "BY", "SELECT", "IN", "LIKE", "BETWEEN", "IS", "HAS", NULL };
    int i;
    for (i = 0; kind == 'a' && words[i]; i++)
    {
        if (!stricmp(words[i], word))
        {
            return 1;
        }
    }
    return 0;
}

static int name(char *b)
{
    if ((kind != 'a' && kind != 'q') || reserved() || strlen(word) > NAMELEN)
    {
        fail(*word ? "A name is expected, not %s." : "A name is missing at the end.", word);
        return 0;
    }
    strcpy(b, word);
    next();
    return 1;
}

void sql_name(const char *s, char *b)
{
    const char *p;
    int plain;
    text = at = s;
    wrong = 0;
    next();
    plain = kind == 'a' && !reserved() && !*at;
    for (p = s; *p; p++)
    {
        plain = plain && *p != ' ' && *p != '-';
    }
    sprintf(b, plain ? "%s" : "\"%s\"", s);
}

/* ---- the tree ---- */

void node_free(NODE *n)
{
    while (n)
    {
        NODE *q = n->next;
        node_free(n->a);
        node_free(n->b);
        free(n->s);
        free(n);
        n = q;
    }
}

static NODE *node(int op, NODE *a, NODE *b)
{
    NODE *n = calloc(1, sizeof(NODE));
    if (!n)
    {
        node_free(a);
        node_free(b);
        return fail("There is not enough memory.", NULL);
    }
    n->op = op;
    n->a = a;
    n->b = b;
    n->sum = -1;
    return n;
}

static NODE *with_text(int op, const char *s)
{
    NODE *n = node(op, NULL, NULL);
    if (n)
    {
        n->s = strdup(s);
        if (!n->s)
        {
            fail("There is not enough memory.", NULL);
        }
    }
    return n;
}

static NODE *either(void);

static const char *const sums[] = { "COUNT", "SUM", "AVG", "MIN", "MAX", NULL };
static const char *const functions[] = { "UPPER", "LOWER", "LENGTH", "LEFT", "RIGHT", "MID", "ROUND", "INT", "ABS", "YEAR", "MONTH", "DAY", "TODAY", "IF", "FIRSTOF", "MONTHOF", NULL };
static const char args_least[] = { 1, 1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1, 0, 2, 1, 1 }, args_most[] = { 1, 1, 1, 2, 2, 3, 2, 1, 1, 1, 1, 1, 0, 3, 9, 1 };

static int which(const char *const *list, const char *s)
{
    int i;
    for (i = 0; list[i]; i++)
    {
        if (!stricmp(list[i], s))
        {
            return i;
        }
    }
    return -1;
}

static NODE *arguments(int *n)
{
    NODE *a = NULL, **p = &a;
    *n = 0;
    if (kind != ')')
    {
        do
        {
            *p = either();
            if (*p)
            {
                p = &(*p)->next;
            }
            ++*n;
        }
        while (sign(','));
    }
    need(')');
    return a;
}

static NODE *thing(void)
{
    NODE *n;
    int i, k;
    char b[LONGEST + 2];
    if (sign('('))
    {
        n = either();
        need(')');
        return n;
    }
    if (kind == 'n')
    {
        n = node(N_NUM, NULL, NULL);
        if (n)
        {
            char *e;
            n->n = strtod(word, &e);
            if (*e)
            {
                fail("%s is not a number.", word);
            }
        }
        next();
        return n;
    }
    if (kind == 's')
    {
        n = with_text(N_STR, word);
        next();
        return n;
    }
    if (take("NULL"))
    {
        return node(N_NULL, NULL, NULL);
    }
    if (is("YES") || is("TRUE") || is("NO") || is("FALSE"))
    {
        n = node(N_NUM, NULL, NULL);
        if (n)
        {
            n->n = is("YES") || is("TRUE");
        }
        next();
        return n;
    }
    if (kind == 'a' && at[strspn(at, " ")] == '(' && (!reserved() || is("LEFT")))
    {
        strcpy(b, word);
        next();
        next();
        if ((i = which(sums, b)) >= 0)
        {
            n = node(N_SUM, NULL, NULL);
            if (n)
            {
                n->src = i;
                n->nf = take("DISTINCT");       /* not for sums */
                if (n->nf)
                {
                    fail("DISTINCT is only for the whole question, behind SELECT.", NULL);
                }
                if (i || !sign('*'))
                {
                    n->a = either();
                }
                need(')');
            }
            return n;
        }
        i = which(functions, b);
        if (i < 0)
        {
            return fail("There is no function %s.", b);
        }
        n = node(N_FUNC, NULL, NULL);
        if (n)
        {
            n->src = i;
            n->a = arguments(&k);
            if (!wrong && (k < args_least[i] || k > args_most[i]))
            {
                fail("%s has too few or too many things in its brackets.", b);
            }
        }
        return n;
    }
    if ((kind == 'a' && !reserved()) || kind == 'q')
    {
        strcpy(b, word);
        next();
        while (sign('.'))
        {
            if ((kind != 'a' && kind != 'q') || strlen(b) + strlen(word) > LONGEST - 2)
            {
                return fail("A field is missing behind the point.", NULL);
            }
            strcat(b, ".");
            strcat(b, word);
            next();
        }
        n = with_text(N_COL, b);
        if (n)
        {
            n->src = -1;
        }
        return n;
    }
    return fail(*word ? "%s is not expected there." : "Something is missing at the end.", word);
}

static NODE *minus(void)
{
    if (sign('-'))
    {
        return node(N_NEG, minus(), NULL);
    }
    sign('+');
    return thing();
}

static NODE *times(void)
{
    NODE *n = minus();
    while (!wrong && (kind == '*' || kind == '/'))
    {
        int op = kind == '*' ? N_MUL : N_DIV;
        next();
        n = node(op, n, minus());
    }
    return n;
}

static NODE *plus(void)
{
    NODE *n = times();
    while (!wrong && (kind == '+' || kind == '-' || kind == CAT))
    {
        int op = kind == '+' ? N_ADD : kind == '-' ? N_SUB : N_CAT;
        next();
        n = node(op, n, times());
    }
    return n;
}

static NODE *compare(void)
{
    NODE *n = plus(), *m;
    int not, k;
    static const char signs[] = { '=', NE, '<', LE, '>', GE };
    const char *p;
    if (wrong)
    {
        return n;
    }
    if (kind && kind != 'a' && kind != 'q' && kind != 's' && kind != 'n' && (p = memchr(signs, kind, 6)) != NULL)
    {
        k = N_EQ + (int)(p - signs);
        next();
        return node(k, n, plus());
    }
    if (take("IS"))
    {
        not = take("NOT");
        if (!take("NULL"))
        {
            must("EMPTY");
        }
        n = node(N_ISNULL, n, NULL);
        return not ? node(N_NOT, n, NULL) : n;
    }
    not = take("NOT");
    if (is("LIKE") || is("HAS"))
    {
        k = is("LIKE") ? N_LIKE : N_HAS;
        next();
        n = node(k, n, plus());
    }
    else if (take("IN"))
    {
        need('(');
        m = arguments(&k);
        n = node(N_IN, n, m);
    }
    else if (take("BETWEEN"))
    {
        m = plus();
        must("AND");
        if (m)
        {
            m->next = plus();
        }
        n = node(N_BETWEEN, n, m);
    }
    else if (not)
    {
        fail("LIKE, HAS, IN or BETWEEN is expected behind NOT.", NULL);
    }
    return not ? node(N_NOT, n, NULL) : n;
}

static NODE *not_(void)
{
    if (take("NOT"))
    {
        return node(N_NOT, not_(), NULL);
    }
    return compare();
}

static NODE *both(void)
{
    NODE *n = not_();
    while (take("AND"))
    {
        n = node(N_AND, n, not_());
    }
    return n;
}

static NODE *either(void)
{
    static int deep;
    NODE *n;
    if (deep > 20)
    {
        return fail("There are too many brackets inside each other.", NULL);
    }
    deep++;
    n = both();
    while (take("OR"))
    {
        n = node(N_OR, n, both());
    }
    deep--;
    return n;
}

/* ---- names become tables and fields ---- */

static int path(NODE *n, TABLE *t, const char *s)
{
    char b[NAMELEN + 1];
    n->nf = 0;
    for (;;)
    {
        int k = strcspn(s, "."), f;
        if (k > NAMELEN || n->nf == 5)
        {
            return 0;
        }
        sprintf(b, "%.*s", k, s);
        f = !stricmp(b, "id") ? -1 : field_named(t, b);
        if (f < 0 && stricmp(b, "id"))
        {
            return 0;
        }
        n->f[n->nf++] = f;
        s += k;
        if (!*s)
        {
            return 1;
        }
        s++;
        if (f < 0 || (t = link_table(&t->f[f])) == NULL)
        {
            return 0;
        }
    }
}

static int bind(SELECT *q, NODE *n, int sums_too)
{
    for (; n && !wrong; n = n->next)
    {
        if (n->op == N_COL)
        {
            int k = strcspn(n->s, "."), i, found = 0;
            for (i = 0; i < q->nfrom && n->s[k]; i++)
            {
                if (strlen(q->alias[i]) == k && !strnicmp(q->alias[i], n->s, k) && path(n, q->t[i], n->s + k + 1))
                {
                    n->src = i;
                    found = 1;
                    break;
                }
            }
            for (i = 0; i < q->nfrom && !found; i++)
            {
                if (path(n, q->t[i], n->s))
                {
                    n->src = i;
                    found = 1;
                }
            }
            if (!found)
            {
                fail("There is no field %s here.", n->s);
                return 0;
            }
        }
        else if (n->op == N_SUM)
        {
            if (!sums_too)
            {
                fail("%s belongs behind SELECT, HAVING or ORDER BY.", sums[n->src]);
                return 0;
            }
            if (q->nsums == MOST_SUMS)
            {
                fail("These are too many sums.", NULL);
                return 0;
            }
            n->sum = q->nsums;
            q->sum[q->nsums++] = n;
            bind(q, n->a, 0);
        }
        else
        {
            bind(q, n->a, sums_too);
            bind(q, n->b, sums_too);
        }
    }
    return !wrong;
}

/* the last table that it needs; -1: none */
static int needs(const NODE *n)
{
    int m = -1, k;
    for (; n; n = n->next)
    {
        if (n->op == N_COL)
        {
            m = n->src > m ? n->src : m;
        }
        k = needs(n->a);
        m = k > m ? k : m;
        k = needs(n->b);
        m = k > m ? k : m;
    }
    return m;
}

/* ---- working it out ---- */

static VAL none(void)
{
    VAL v;
    memset(&v, 0, sizeof v);
    return v;
}

static VAL num(double n, int dec)
{
    VAL v = none();
    v.k = V_NUM;
    v.n = n;
    v.dec = dec;
    return v;
}

static VAL str(const char *s)
{
    VAL v = none();
    if (*s)
    {
        v.k = V_STR;
        v.s = s;
    }
    return v;
}

static const char *words_of(VAL v)
{
    char *b;
    if (v.k == V_NONE)
    {
        return "";
    }
    if (v.k == V_STR)
    {
        return v.s;
    }
    b = pool(LONGEST);
    if (v.k == V_LINK)
    {
        ROW *r = v.t ? row_find(v.t, (long)v.n) : NULL;
        *b = 0;
        if (r)
        {
            row_title(v.t, r, b);
        }
        return b;
    }
    if (v.dec > 0)
    {
        sprintf(b, "%.*f", v.dec, v.n);
    }
    else
    {
        sprintf(b, "%.10g", v.n);
    }
    if (*b == '-' && !b[strspn(b, "-0.")])      /* -0 */
    {
        return b + 1;
    }
    return b;
}

static int number_of(const char *s, double *n)
{
    char *e;
    if (!strchr("0123456789-+.", *s) || !*s)
    {
        return 0;
    }
    *n = strtod(s, &e);
    return !*e;
}

static double number(VAL v)
{
    double n = 0;
    if (v.k == V_STR)
    {
        number_of(v.s, &n);
        return n;
    }
    return v.k ? v.n : 0;
}

static int day_of(VAL v, long *d)
{
    if (v.k != V_STR || strlen(v.s) != 10 || v.s[4] != '-' || v.s[7] != '-')
    {
        return 0;
    }
    *d = date_parse(v.s);
    return *d != DATE_NONE;
}

static VAL day(long d)
{
    char *b = pool(12);
    return str(date_format(d, "%y-%m-%D", b, 12));
}

static int truth(VAL v)
{
    return v.k == V_STR ? *v.s != 0 && strcmp(v.s, "0") : v.k && v.n != 0;
}

/* -1, 0, 1. An empty one comes first */
static int order(VAL a, VAL b)
{
    double x, y;
    if (!a.k || !b.k)
    {
        return (a.k != 0) - (b.k != 0);
    }
    if (a.k != V_STR && b.k != V_STR && !(a.k == V_LINK && b.k == V_LINK && a.t != b.t))
    {
        return a.n < b.n ? -1 : a.n > b.n;
    }
    if (a.k == V_NUM && number_of(b.s, &y))
    {
        return a.n < y ? -1 : a.n > y;
    }
    if (b.k == V_NUM && number_of(a.s, &x))
    {
        return x < b.n ? -1 : x > b.n;
    }
    {
        int r = stricmp(words_of(a), words_of(b));
        return r < 0 ? -1 : r > 0;
    }
}

static int like(const char *s, const char *p)
{
    for (; *p; p++)
    {
        if (*p == '%')
        {
            while (*p == '%')
            {
                p++;
            }
            if (!*p)
            {
                return 1;
            }
            for (; *s; s++)
            {
                if (like(s, p))
                {
                    return 1;
                }
            }
            return 0;
        }
        if (!*s || (*p != '_' && tolower((unsigned char)*p) != tolower((unsigned char)*s)))
        {
            return 0;
        }
        s++;
    }
    return !*s;
}

static VAL value(SELECT *q, const NODE *n);

static VAL cell(TABLE *t, const ROW *r, int f)
{
    const char *s;
    double x;
    VAL v;
    if (f < 0)
    {
        return num(r->id, 0);
    }
    if (t->f[f].type == T_FORMULA)
    {
        char *b = pool(LONGEST);
        int dec;
        if (!formula_value(t, r, f, b))
        {
            return str(b);
        }
        dec = strchr(b, '.') ? strlen(strchr(b, '.')) - 1 : 0;
        return num(strtod(b, NULL), dec > 2 ? -1 : dec);
    }
    s = r->v[f];
    if (!s)
    {
        return none();
    }
    switch (t->f[f].type)
    {
        case T_NUMBER:
            x = strtod(s, NULL);
            return num(x, strchr(s, '.') ? -1 : 0);
        case T_MONEY: return num(strtod(s, NULL), 2);
        case T_YESNO:
            v = num(1, 0);
            return v;
        case T_LINK:
            v = num(atol(s), 0);
            v.k = V_LINK;
            v.t = link_table(&t->f[f]);
            return v;
    }
    return str(s);
}

static VAL column(SELECT *q, const NODE *n)
{
    TABLE *t = q->t[n->src];
    const ROW *r = q->r[n->src];
    int i;
    for (i = 0; r && i < n->nf - 1; i++)
    {
        const char *s = r->v[n->f[i]];
        t = link_table(&t->f[n->f[i]]);
        r = s && t ? row_find(t, atol(s)) : NULL;
    }
    return r ? cell(t, r, n->f[i]) : none();
}

static int most(int a, int b)
{
    return a < 0 || b < 0 ? -1 : a > b ? a : b;
}

static VAL function(SELECT *q, const NODE *n)
{
    VAL v = none(), w = none(), x = none();
    const char *s;
    char *b;
    double d;
    int k, m, len, year, month, mday;
    long date;
    if (n->src == 12)
    {
        return day(date_today());
    }
    v = value(q, n->a);
    if (n->src == 13)                           /* IF: only what is needed */
    {
        const NODE *a = truth(v) ? n->a->next : n->a->next->next;
        return a ? value(q, a) : none();
    }
    if (n->src == 14)
    {
        const NODE *a;
        for (a = n->a->next; a && !v.k; a = a->next)
        {
            v = value(q, a);
        }
        return v;
    }
    if (n->a->next)
    {
        w = value(q, n->a->next);
        if (n->a->next->next)
        {
            x = value(q, n->a->next->next);
        }
    }
    switch (n->src)
    {
        case 0:
        case 1:
            s = words_of(v);
            b = pool(strlen(s));
            for (k = 0; s[k]; k++)
            {
                b[k] = n->src ? tolower((unsigned char)s[k]) : toupper((unsigned char)s[k]);
            }
            b[k] = 0;
            return str(b);
        case 2: return num(strlen(words_of(v)), 0);
        case 3:
        case 4:
        case 5:
            s = words_of(v);
            len = strlen(s);
            d = number(w);
            m = d < 0 ? 0 : d > 9999 ? 9999 : (int)d;
            k = 0;
            if (n->src == 4)
            {
                k = m < len ? len - m : 0;
            }
            else if (n->src == 5)
            {
                k = m ? m - 1 : 0;
                d = x.k ? number(x) : 9999;
                m = d < 0 ? 0 : d > 9999 ? 9999 : (int)d;
            }
            k = k > len ? len : k;
            m = m > len - k ? len - k : m;
            b = pool(m);
            sprintf(b, "%.*s", m, s + k);
            return str(b);
        case 6:
            k = (int)number(w);
            k = k < 0 ? 0 : k > 9 ? 9 : k;
            d = pow(10, k);
            return v.k ? num(floor(fabs(number(v)) * d + 0.5) / d * (number(v) < 0 ? -1 : 1), k) : v;
        case 7: return v.k ? num(floor(number(v)), 0) : v;
        case 8: return v.k ? num(fabs(number(v)), v.dec) : v;
    }
    if (!day_of(v, &date))
    {
        return none();
    }
    if (n->src == 15)                           /* 2026-12, to group by */
    {
        b = pool(8);
        sprintf(b, "%.7s", v.s);
        return str(b);
    }
    date_split(date, &year, &month, &mday);
    return num(n->src == 9 ? year : n->src == 10 ? month : mday, 0);
}

static VAL summed(SELECT *q, const NODE *n)
{
    const SUMS *s;
    if (!q->g || n->sum < 0)
    {
        return none();
    }
    s = &q->g->s[n->sum];
    switch (n->src)
    {
        case 0: return num(s->n, 0);
        case 1: return num(s->sum, s->dec);
        case 2: return s->n ? num(s->sum / s->n, s->dec > 0 ? s->dec : -1) : none();
        case 3: return s->low;
    }
    return s->high;
}

static VAL value(SELECT *q, const NODE *n)
{
    VAL a, b;
    const NODE *p;
    long d, e;
    int k;
    if (!n)
    {
        return none();
    }
    switch (n->op)
    {
        case N_NUM: return num(n->n, n->n == floor(n->n) ? 0 : -1);
        case N_STR: return str(n->s);
        case N_NULL: return none();
        case N_COL: return column(q, n);
        case N_SUM: return summed(q, n);
        case N_FUNC: return function(q, n);
        case N_AND: return num(truth(value(q, n->a)) && truth(value(q, n->b)), 0);
        case N_OR: return num(truth(value(q, n->a)) || truth(value(q, n->b)), 0);
        case N_NOT: return num(!truth(value(q, n->a)), 0);
    }
    a = value(q, n->a);
    switch (n->op)
    {
        case N_NEG: return a.k ? num(-number(a), a.dec) : a;
        case N_ISNULL: return num(!a.k, 0);
        case N_IN:
            for (p = n->b; p; p = p->next)
            {
                if (!order(a, value(q, p)))
                {
                    return num(1, 0);
                }
            }
            return num(0, 0);
        case N_BETWEEN: return num(a.k && order(a, value(q, n->b)) >= 0 && order(a, value(q, n->b->next)) <= 0, 0);
    }
    b = value(q, n->b);
    switch (n->op)
    {
        case N_ADD:
        case N_SUB:
            if (day_of(a, &d))
            {
                if (n->op == N_SUB && day_of(b, &e))
                {
                    return num(d - e, 0);
                }
                return day(n->op == N_ADD ? d + (long)number(b) : d - (long)number(b));
            }
            if (!a.k && !b.k)
            {
                return a;
            }
            return num(n->op == N_ADD ? number(a) + number(b) : number(a) - number(b), most(a.k ? a.dec : 0, b.k ? b.dec : 0));
        case N_MUL: return a.k && b.k ? num(number(a) * number(b), most(a.dec, b.dec) == -1 && (a.dec == 2 || b.dec == 2) ? 2 : most(a.dec, b.dec)) : none();
        case N_DIV: return a.k && number(b) != 0 ? num(number(a) / number(b), a.dec > 0 ? a.dec : -1) : none();
        case N_CAT:
        {
            const char *s = words_of(a), *t = words_of(b);
            char *c;
            k = strlen(s);
            c = pool(k + strlen(t));
            sprintf(c, "%.*s%.*s", k > LONGEST ? LONGEST : k, s, LONGEST, t);
            return str(c);
        }
        case N_LIKE: return num(like(words_of(a), words_of(b)), 0);
        case N_HAS: return num(a.k && letters_in(words_of(a), words_of(b)), 0);
    }
    if (n->op != N_EQ && n->op != N_NE && (!a.k || !b.k))
    {
        return num(0, 0);
    }
    if ((a.k == V_NUM && !b.k && a.n == 0) || (b.k == V_NUM && !a.k && b.n == 0))          /* an empty yes/no is no */
    {
        k = 0;
    }
    else
    {
        k = order(a, b);
    }
    switch (n->op)
    {
        case N_EQ: return num(!k, 0);
        case N_NE: return num(k != 0, 0);
        case N_LT: return num(k < 0, 0);
        case N_LE: return num(k <= 0, 0);
        case N_GT: return num(k > 0, 0);
    }
    return num(k >= 0, 0);
}

/* ---- formulas in tables ---- */

static NODE *formula(TABLE *t, const char *s)
{
    static SELECT q;
    NODE *n;
    text = at = s;
    wrong = 0;
    memset(&q, 0, sizeof q);
    q.nfrom = 1;
    q.t[0] = t;
    strcpy(q.alias[0], t->name);
    next();
    n = either();
    if (!wrong && kind)
    {
        fail("%s is not expected there.", word);
    }
    if (!wrong)
    {
        bind(&q, n, 0);
    }
    if (wrong)
    {
        node_free(n);
        return NULL;
    }
    return n;
}

int formula_check(TABLE *t, const char *s)
{
    NODE *n = formula(t, s);
    node_free(n);
    return n != NULL;
}

int formula_value(TABLE *t, const ROW *r, int f, char *b)
{
    static int deep;
    static SELECT own[4];
    FIELD *p = &t->f[f];
    SELECT *q;
    VAL v;
    *b = 0;
    if (deep > 3)                               /* a formula that uses itself */
    {
        return 0;
    }
    if (!p->calc)
    {
        const char *a = at, *x = text;          /* perhaps in the middle of a statement */
        char w[sizeof why];
        int k = kind, bad = wrong;
        strcpy(w, why);
        p->calc = formula(t, p->extra ? p->extra : "");
        if (!p->calc)
        {
            sprintf(b, "?");
        }
        strcpy(why, w);
        at = a;
        text = x;
        kind = k;
        wrong = bad;
        if (!p->calc)
        {
            return 0;
        }
    }
    q = &own[deep];
    q->nfrom = 1;
    q->t[0] = t;
    q->r[0] = (ROW *)r;
    if (!deep && !busy)                         /* nobody else empties the pool */
    {
        pool_empty();
    }
    deep++;
    v = value(q, p->calc);
    sprintf(b, "%.*s", LONGEST, words_of(v));
    deep--;
    return v.k == V_NUM;
}

/* ---- SELECT ---- */

void result_free(RESULT *r)
{
    long i;
    if (r)
    {
        for (i = 0; i < r->n; i++)
        {
            free(r->row[i]);
        }
        free(r->row);
        free(r->id);
        free(r);
    }
}

static void select_free(SELECT *q)
{
    int i;
    GROUP *g, *n;
    for (i = 0; i < MAXFIELDS; i++)
    {
        node_free(q->item[i]);
    }
    for (i = 0; i < MOST_FROM; i++)
    {
        node_free(q->on[i]);
        free(q->head[i]);
        free(q->chain[i]);
    }
    for (i = 0; i < MOST_KEYS; i++)
    {
        node_free(q->group[i]);
        node_free(q->order[i]);
    }
    node_free(q->where);
    node_free(q->having);
    for (g = q->groups; g; g = n)
    {
        n = g->next;
        for (i = 0; i < MOST_SUMS; i++)
        {
            free(g->s[i].lows);
            free(g->s[i].highs);
        }
        free(g->key);
        free(g);
    }
    free(q);
}

static void item_name(SELECT *q, int i, int from, int to)
{
    const NODE *n = q->item[i];
    char *b = q->name[i];
    if (n && n->op == N_COL)
    {
        const char *s = strrchr(n->s, '.');
        sprintf(b, "%.24s", s ? s + 1 : n->s);
    }
    else
    {
        while (to > from && text[to - 1] == ' ')
        {
            to--;
        }
        sprintf(b, "%.*s", to - from > NAMELEN ? NAMELEN : to - from, text + from);
    }
}

static int from_table(SELECT *q)
{
    char b[NAMELEN + 1];
    int i = q->nfrom;
    if (i == MOST_FROM)
    {
        fail("These are too many tables for one question.", NULL);
        return 0;
    }
    if (!name(b))
    {
        return 0;
    }
    q->t[i] = table_named(b);
    if (!q->t[i])
    {
        fail("There is no table %s.", b);
        return 0;
    }
    strcpy(q->alias[i], b);
    take("AS");
    if ((kind == 'a' || kind == 'q') && !reserved())
    {
        name(q->alias[i]);
    }
    q->nfrom++;
    return !wrong;
}

static NODE *column_node(int src, int f)
{
    NODE *n = node(N_COL, NULL, NULL);
    if (n)
    {
        n->src = src;
        n->nf = 1;
        n->f[0] = f;
        n->s = strdup("");
    }
    return n;
}

/* a JOIN without ON: the link between the new table and one of those before it */
static NODE *the_link(SELECT *q)
{
    int s = q->nfrom - 1, i, k;
    for (i = s - 1; i >= 0; i--)
    {
        for (k = 0; k < q->t[i]->nf; k++)
        {
            if (link_table(&q->t[i]->f[k]) == q->t[s])
            {
                return node(N_EQ, column_node(i, k), column_node(s, -1));
            }
        }
        for (k = 0; k < q->t[s]->nf; k++)
        {
            if (link_table(&q->t[s]->f[k]) == q->t[i])
            {
                return node(N_EQ, column_node(s, k), column_node(i, -1));
            }
        }
    }
    return fail("%s has no link to the tables before it: ON is needed.", q->t[s]->name);
}

/* can the records of a table be found without looking at all of them? */
static void quick(SELECT *q, int s, NODE *n)
{
    int i;
    if (!n || q->how[s])
    {
        return;
    }
    if (n->op == N_AND)
    {
        quick(q, s, n->a);
        quick(q, s, n->b);
        return;
    }
    for (i = 0; n->op == N_EQ && i < 2 && !q->how[s]; i++)
    {
        NODE *c = i ? n->b : n->a, *o = i ? n->a : n->b;
        if (!c || !o || c->op != N_COL || c->src != s || c->nf != 1 || needs(o) >= s)
        {
            continue;
        }
        if (c->f[0] < 0)
        {
            q->how[s] = 1;
            q->key[s] = o;
        }
        else if (link_table(&q->t[s]->f[c->f[0]]) && o->op == N_COL)          /* the other side is a number or a link too */
        {
            TABLE *t = q->t[s], *to = link_table(&t->f[c->f[0]]), *ot = q->t[o->src];
            long k;
            int f;
            for (f = 0; f < o->nf - 1; f++)
            {
                ot = link_table(&ot->f[o->f[f]]);
            }
            f = o->f[o->nf - 1];
            if (!(f < 0 ? ot == to : link_table(&ot->f[f]) == to))
            {
                continue;
            }
            q->head[s] = malloc((to->n + 1) * sizeof(long));
            q->chain[s] = malloc((t->n + 1) * sizeof(long));
            if (!q->head[s] || !q->chain[s])
            {
                free(q->head[s]);
                free(q->chain[s]);
                q->head[s] = q->chain[s] = NULL;
                return;                         /* then the slow way */
            }
            for (k = 0; k < to->n; k++)
            {
                q->head[s][k] = -1;
            }
            for (k = t->n - 1; k >= 0; k--)
            {
                const char *v = t->row[k]->v[c->f[0]];
                long at_ = v ? row_index(to, atol(v)) : -1;
                if (at_ >= 0)
                {
                    q->chain[s][k] = q->head[s][at_];
                    q->head[s][at_] = k;
                }
            }
            q->to[s] = to;
            q->key[s] = o;
            q->how[s] = 2;
        }
    }
}

static int by_order(const void *a, const void *b);
static SELECT *sorting;

/* a line of the result: its cells, then the keys to sort by */
static void add_line(SELECT *q)
{
    RESULT *r = q->out;
    const char *s[MAXFIELDS];
    VAL key[MOST_KEYS];
    long size = 0;
    int i, n = q->nitems;
    char **row, *p;
    if (q->limit >= 0 && !q->norder && r->n >= q->limit)
    {
        q->stop = 1;
        return;
    }
    for (i = 0; i < n; i++)
    {
        VAL v = value(q, q->item[i]);
        const NODE *m = q->item[i];
        s[i] = words_of(v);
        if (m->op == N_COL && v.k)              /* yes and no are words here */
        {
            TABLE *t = q->t[m->src];
            int k;
            for (k = 0; t && k < m->nf - 1; k++)
            {
                t = link_table(&t->f[m->f[k]]);
            }
            if (t && m->f[m->nf - 1] >= 0 && t->f[m->f[m->nf - 1]].type == T_YESNO)
            {
                s[i] = "Yes";
                v.k = V_STR;
            }
        }
        if (v.k == V_STR || v.k == V_LINK)
        {
            r->right[i] = 0;
        }
        else if (v.k == V_NUM && r->right[i] < 0)
        {
            r->right[i] = 1;
        }
        size += strlen(s[i]) + 1;
        r->width[i] = strlen(s[i]) > r->width[i] ? strlen(s[i]) : r->width[i];
    }
    if (q->distinct)
    {
        long k;
        for (k = 0; k < r->n; k++)
        {
            for (i = 0; i < n && !strcmp(r->row[k][i], s[i]); i++)
            {
            }
            if (i == n)
            {
                return;
            }
        }
    }
    for (i = 0; i < q->norder; i++)
    {
        key[i] = value(q, q->by_item[i] >= 0 ? q->item[q->by_item[i]] : q->order[i]);
        if (key[i].k == V_LINK)
        {
            key[i] = str(words_of(key[i]));
        }
        size += key[i].k == V_STR ? strlen(key[i].s) + 1 : 0;
    }
    if (r->n == r->room)
    {
        long room = r->room * 3 / 2 + 50;
        char ***a = realloc(r->row, room * sizeof *a);
        long *d;
        if (a)
        {
            r->row = a;
        }
        d = a ? realloc(r->id, room * sizeof *d) : NULL;
        if (!d)
        {
            fail("There is not enough memory for the answer.", NULL);
            q->stop = 1;
            return;
        }
        r->id = d;
        r->room = room;
    }
    row = malloc((n + 1) * sizeof(char *) + q->norder * sizeof(VAL) + size);
    if (!row)
    {
        fail("There is not enough memory for the answer.", NULL);
        q->stop = 1;
        return;
    }
    p = (char *)(row + n + 1) + q->norder * sizeof(VAL);
    for (i = 0; i < n; i++)
    {
        row[i] = p;
        strcpy(p, s[i]);
        p += strlen(p) + 1;
    }
    for (i = 0; i < q->norder; i++)
    {
        if (key[i].k == V_STR)
        {
            strcpy(p, key[i].s);
            key[i].s = p;
            p += strlen(p) + 1;
        }
    }
    memcpy(row + n + 1, key, q->norder * sizeof(VAL));
    row[n] = (char *)r->n;                      /* as they came, for those that are equal */
    r->id[r->n] = r->of && q->r[0] ? q->r[0]->id : 0;
    r->row[r->n++] = row;
}

static void add_to_sums(SELECT *q, GROUP *g)
{
    int i;
    for (i = 0; i < q->nsums; i++)
    {
        SUMS *s = &g->s[i];
        const NODE *n = q->sum[i];
        VAL v;
        double x;
        if (!n->a)
        {
            s->n++;
            continue;
        }
        v = value(q, n->a);
        if (!v.k)
        {
            continue;
        }
        if (n->src >= 3)
        {
            int low = n->src == 3;
            VAL *best = low ? &s->low : &s->high;
            char **keep = low ? &s->lows : &s->highs;
            if (v.k == V_LINK)
            {
                v = str(words_of(v));
            }
            if (!s->n || (low ? order(v, *best) < 0 : order(v, *best) > 0))
            {
                if (v.k == V_STR)
                {
                    free(*keep);
                    *keep = strdup(v.s);
                    v.s = *keep ? *keep : "";
                }
                *best = v;
            }
        }
        x = number(v);
        s->sum += x;
        s->dec = s->n ? most(s->dec, v.dec) : v.dec;
        s->n++;
    }
}

static GROUP *group_of(SELECT *q)
{
    char *key = pool(LONGEST * 2);
    int i, n = 0;
    unsigned h = 0;
    GROUP *g;
    *key = 0;
    for (i = 0; i < q->ngroup; i++)
    {
        const char *s = words_of(value(q, q->group[i]));
        int k = strlen(s);
        k = k > LONGEST * 2 - n - 2 ? LONGEST * 2 - n - 2 : k;
        memcpy(key + n, s, k);
        n += k;
        key[n++] = 1;
        key[n] = 0;
    }
    for (i = 0; key[i]; i++)
    {
        h = h * 31 + (unsigned char)key[i];
    }
    h &= 63;
    for (g = q->bucket[h]; g; g = g->chain)
    {
        if (!strcmp(g->key, key))
        {
            return g;
        }
    }
    g = calloc(1, sizeof(GROUP));
    if (g && (g->key = strdup(key)) == NULL)
    {
        free(g);
        g = NULL;
    }
    if (!g)
    {
        fail("There is not enough memory for the answer.", NULL);
        q->stop = 1;
        return NULL;
    }
    memcpy(g->r, q->r, sizeof g->r);
    g->chain = q->bucket[h];
    q->bucket[h] = g;
    if (q->last)
    {
        q->last->next = g;
    }
    else
    {
        q->groups = g;
    }
    q->last = g;
    return g;
}

static void one(SELECT *q)
{
    if (q->where && !truth(value(q, q->where)))
    {
        return;
    }
    if (q->ngroup || q->nsums)
    {
        GROUP *g = group_of(q);
        if (g)
        {
            add_to_sums(q, g);
        }
    }
    else
    {
        add_line(q);
    }
}

static void walk(SELECT *q, int s)
{
    TABLE *t;
    long i, found = 0;
    if (s == q->nfrom)
    {
        one(q);
        if (s == 1)
        {
            pool_empty();
        }
        return;
    }
    t = q->t[s];
    if (q->how[s])
    {
        VAL v = value(q, q->key[s]);
        i = v.k == V_NONE ? -1 : q->how[s] == 1 ? row_index(t, (long)number(v)) : row_index(q->to[s], (long)number(v));
        i = i >= 0 && q->how[s] == 2 ? q->head[s][i] : i;
    }
    else
    {
        i = t->n ? 0 : -1;
    }
    while (i >= 0 && !q->stop)
    {
        q->r[s] = t->row[i];
        if (!q->on[s] || truth(value(q, q->on[s])))
        {
            found++;
            walk(q, s + 1);
        }
        i = q->how[s] == 2 ? q->chain[s][i] : q->how[s] || i + 1 >= t->n ? -1 : i + 1;
        if (!s)
        {
            pool_empty();
        }
    }
    if (!found && q->left[s] && !q->stop)
    {
        q->r[s] = NULL;
        walk(q, s + 1);
    }
    q->r[s] = NULL;
}

static int by_order(const void *a, const void *b)
{
    char **x = *(char ***)a, **y = *(char ***)b;
    const VAL *v = (const VAL *)(x + sorting->nitems + 1), *w = (const VAL *)(y + sorting->nitems + 1);
    int i, r;
    for (i = 0; i < sorting->norder; i++)
    {
        r = order(v[i], w[i]);
        if (r)
        {
            return sorting->down[i] ? -r : r;
        }
    }
    return (long)x[sorting->nitems] < (long)y[sorting->nitems] ? -1 : 1;
}

/* the lists behind GROUP BY and ORDER BY */
static int keys(NODE **list, short *down)
{
    int n = 0;
    do
    {
        if (n == MOST_KEYS)
        {
            fail("There are too many things to sort or group by.", NULL);
            return n;
        }
        list[n] = either();
        if (down)
        {
            down[n] = take("DESC");
            if (!down[n])
            {
                take("ASC");
            }
        }
        n++;
    }
    while (sign(','));
    return n;
}

static RESULT *question(void)
{
    SELECT *q = calloc(1, sizeof(SELECT));
    RESULT *r = calloc(1, sizeof(RESULT));
    int all = 0, i, k, from;
    if (!q || !r)
    {
        free(q);
        free(r);
        return fail("There is not enough memory.", NULL);
    }
    q->limit = -1;
    q->out = r;
    q->distinct = take("DISTINCT");
    do
    {
        if (sign('*'))
        {
            all = 1;
            continue;
        }
        if (q->nitems == MAXFIELDS)
        {
            fail("An answer has 30 columns at the most.", NULL);
            break;
        }
        from = q->from[q->nitems] = begin;
        q->item[q->nitems] = either();
        if (wrong)
        {
            break;
        }
        item_name(q, q->nitems, from, begin);
        if (take("AS") || kind == 'q' || (kind == 'a' && !reserved()))
        {
            name(q->name[q->nitems]);
        }
        q->nitems++;
    }
    while (sign(','));
    if (must("FROM") && from_table(q))
    {
        while (!wrong && (is("JOIN") || is("LEFT") || is("INNER") || kind == ','))
        {
            int left = take("LEFT"), comma = sign(',');
            take("INNER");
            if (!comma)
            {
                must("JOIN");
            }
            if (!from_table(q))
            {
                break;
            }
            k = q->nfrom - 1;
            q->left[k] = left;
            if (take("ON"))
            {
                q->on[k] = either();
                bind(q, q->on[k], 0);
            }
            else if (!comma)
            {
                q->on[k] = the_link(q);
            }
            if (!wrong)
            {
                quick(q, k, q->on[k]);
            }
        }
    }
    if (take("WHERE"))
    {
        q->where = either();
        bind(q, q->where, 0);
    }
    if (take("GROUP"))
    {
        must("BY");
        q->ngroup = keys(q->group, NULL);
        for (i = 0; i < q->ngroup; i++)         /* the name of a column of the answer is fine too */
        {
            NODE *n = q->group[i];
            for (k = 0; n && n->op == N_COL && k < q->nitems; k++)
            {
                if (!stricmp(q->name[k], n->s) && q->item[k] && (q->item[k]->op != N_COL || stricmp(q->item[k]->s, n->s)))
                {
                    const char *a = at;
                    int was = kind;
                    char w[sizeof word];
                    strcpy(w, word);
                    at = text + q->from[k];
                    next();
                    node_free(n);
                    q->group[i] = either();
                    at = a;
                    kind = was;
                    strcpy(word, w);
                    break;
                }
            }
            bind(q, q->group[i], 0);
        }
    }
    if (take("HAVING"))
    {
        q->having = either();
        bind(q, q->having, 1);
    }
    if (take("ORDER"))
    {
        must("BY");
        q->norder = keys(q->order, q->down);
    }
    if (take("LIMIT"))
    {
        q->limit = kind == 'n' ? atol(word) : 0;
        if (kind != 'n')
        {
            fail("A number is expected behind LIMIT.", NULL);
        }
        next();
    }
    if (!wrong && kind && kind != ';')
    {
        fail("%s is not expected there.", word);
    }
    for (i = 0; i < q->nfrom && all && !wrong; i++)
    {
        for (k = 0; k < q->t[i]->nf && q->nitems < MAXFIELDS; k++)
        {
            q->item[q->nitems] = column_node(i, k);
            strcpy(q->name[q->nitems++], q->t[i]->f[k].name);
        }
    }
    for (i = 0; i < q->nitems && !wrong; i++)
    {
        if (q->item[i]->op != N_COL || *q->item[i]->s)
        {
            bind(q, q->item[i], 1);
        }
    }
    for (i = 0; i < q->norder && !wrong; i++)
    {
        NODE *n = q->order[i];
        q->by_item[i] = -1;
        if (n->op == N_NUM && n->n >= 1 && n->n <= q->nitems)
        {
            q->by_item[i] = (int)n->n - 1;
        }
        for (k = 0; n->op == N_COL && k < q->nitems; k++)
        {
            if (!stricmp(q->name[k], n->s))
            {
                q->by_item[i] = k;
                break;
            }
        }
        if (q->by_item[i] < 0)
        {
            bind(q, n, 1);
        }
    }
    if (!wrong)
    {
        r->nc = q->nitems;
        for (i = 0; i < r->nc; i++)
        {
            strcpy(r->name[i], q->name[i]);
            r->right[i] = -1;
            r->width[i] = strlen(r->name[i]);
        }
        r->of = q->nfrom == 1 && !q->ngroup && !q->nsums && !q->distinct ? q->t[0] : NULL;
        r->changed = -1;
        walk(q, 0);
        if ((q->ngroup || q->nsums) && !wrong)
        {
            if (!q->groups && !q->ngroup)       /* the sum of nothing */
            {
                group_of(q);
            }
            q->stop = 0;
            for (q->g = q->groups; q->g && !q->stop; q->g = q->g->next)
            {
                memcpy(q->r, q->g->r, sizeof q->r);
                if (!q->having || truth(value(q, q->having)))
                {
                    add_line(q);
                }
                pool_empty();
            }
        }
        if (q->norder && r->n > 1)
        {
            long *id = r->id, n;
            sorting = q;
            qsort(r->row, r->n, sizeof *r->row, by_order);
            r->id = malloc(r->room * sizeof *r->id);
            for (n = 0; r->id && n < r->n; n++)
            {
                r->id[n] = id[(long)r->row[n][r->nc]];
            }
            if (!r->id)
            {
                r->id = id;
                r->of = NULL;
            }
            else
            {
                free(id);
            }
        }
        while (q->limit >= 0 && r->n > q->limit)
        {
            free(r->row[--r->n]);
        }
        for (i = 0; i < r->nc; i++)
        {
            r->right[i] = r->right[i] > 0;
        }
    }
    select_free(q);
    if (wrong)
    {
        result_free(r);
        return NULL;
    }
    return r;
}

/* ---- the others ---- */

static RESULT *done(long n)
{
    RESULT *r = wrong ? NULL : calloc(1, sizeof(RESULT));
    if (r)
    {
        r->changed = n;
    }
    return r;
}

static TABLE *the_table(void)
{
    char b[NAMELEN + 1];
    TABLE *t;
    if (!name(b))
    {
        return NULL;
    }
    t = table_named(b);
    return t ? t : fail("There is no table %s.", b);
}

static void set_value(TABLE *t, ROW *r, int f, VAL v)
{
    char b[24];
    const char *s = words_of(v);
    if (t->f[f].type == T_LINK && (v.k == V_LINK || v.k == V_NUM))
    {
        TABLE *to = link_table(&t->f[f]);
        if (v.n && (!to || !row_find(to, (long)v.n) || (v.k == V_LINK && v.t != to)))
        {
            fail("There is no such record for %s.", t->f[f].name);
            return;
        }
        sprintf(b, "%ld", (long)v.n);
        free(r->v[f]);
        r->v[f] = v.n ? strdup(b) : NULL;
        dirty = 1;
        return;
    }
    if (!cell_set(t, r, f, s))
    {
        wrong = 1;
        kind = 0;
    }
}

static RESULT *insert(void)
{
    TABLE *t;
    int f[MAXFIELDS], n = 0, i, k;
    long count = 0;
    char b[NAMELEN + 1];
    must("INTO");
    t = the_table();
    if (!t)
    {
        return NULL;
    }
    if (sign('('))
    {
        do
        {
            if (n == MAXFIELDS || !name(b))
            {
                return fail("There are too many fields.", NULL);
            }
            f[n] = field_named(t, b);
            if (f[n++] < 0)
            {
                return fail("There is no field %s.", b);
            }
        }
        while (sign(','));
        need(')');
    }
    else
    {
        for (i = 0; i < t->nf; i++)
        {
            if (t->f[i].type != T_FORMULA)
            {
                f[n++] = i;
            }
        }
    }
    must("VALUES");
    do
    {
        SELECT q;
        NODE *a, *p;
        ROW *r;
        need('(');
        a = arguments(&k);
        if (!wrong && k != n)
        {
            fail(k < n ? "There are fewer values than fields." : "There are more values than fields.", NULL);
        }
        memset(&q, 0, sizeof q);
        r = !wrong && bind(&q, a, 0) ? row_new(t) : NULL;
        for (i = 0, p = a; r && p && !wrong; p = p->next)
        {
            set_value(t, r, f[i++], value(&q, p));
        }
        if (r && !wrong && row_lacks(t, r))
        {
            fail("%s must not be empty.", row_lacks(t, r));
        }
        if (r && wrong)
        {
            row_drop(t, r->id);
        }
        node_free(a);
        pool_empty();
        count += !wrong;
    }
    while (!wrong && sign(','));
    return done(count);
}

static RESULT *update(int away)
{
    TABLE *t;
    SELECT *q;
    int f[MAXFIELDS], n = 0, i;
    NODE *v[MAXFIELDS];
    long count = 0, k;
    char b[NAMELEN + 1];
    if (away)
    {
        must("FROM");
    }
    t = the_table();
    if (!t || (q = calloc(1, sizeof(SELECT))) == NULL)
    {
        return fail("There is not enough memory.", NULL);
    }
    q->nfrom = 1;
    q->t[0] = t;
    strcpy(q->alias[0], t->name);
    if (!away && must("SET"))
    {
        do
        {
            if (n == MAXFIELDS || !name(b))
            {
                break;
            }
            f[n] = field_named(t, b);
            if (f[n] < 0)
            {
                fail("There is no field %s.", b);
                break;
            }
            need('=');
            v[n] = either();
            bind(q, v[n++], 0);
        }
        while (sign(','));
    }
    if (take("WHERE"))
    {
        q->where = either();
        bind(q, q->where, 0);
    }
    if (!wrong && kind && kind != ';')
    {
        fail("%s is not expected there.", word);
    }
    for (k = away ? t->n - 1 : 0; !wrong && k >= 0 && k < t->n; k += away ? -1 : 1)
    {
        q->r[0] = t->row[k];
        if (!q->where || truth(value(q, q->where)))
        {
            count++;
            if (away)
            {
                row_drop(t, t->row[k]->id);
            }
            for (i = 0; i < n && !wrong; i++)
            {
                set_value(t, t->row[k], f[i], value(q, v[i]));
            }
        }
        pool_empty();
    }
    while (n)
    {
        node_free(v[--n]);
    }
    select_free(q);
    return done(count);
}

static RESULT *create(void)
{
    static const struct { const char *s; int type; } words[] = { { "TEXT", T_TEXT }, { "VARCHAR", T_TEXT }, { "CHAR", T_TEXT }, { "NUMBER", T_NUMBER }, { "INTEGER", T_NUMBER }, { "INT", T_NUMBER },
        { "REAL", T_NUMBER }, { "MONEY", T_MONEY }, { "DATE", T_DATE }, { "YESNO", T_YESNO }, { "BOOLEAN", T_YESNO }, { "CHOICE", T_CHOICE }, { "LINK", T_LINK }, { "FORMULA", T_FORMULA } };
    char b[NAMELEN + 1], x[LONGEST + 1];
    TABLE *t;
    int i;
    must("TABLE");
    if (!name(b))
    {
        return NULL;
    }
    t = table_new(b);
    if (!t)
    {
        wrong = 1;
        return NULL;
    }
    need('(');
    do
    {
        int flags = 0;
        if (!name(b))
        {
            break;
        }
        for (i = 0; i < 14 && !(kind == 'a' && !stricmp(word, words[i].s)); i++)
        {
        }
        if (i == 14)
        {
            fail("%s is not a kind of field.", word);
            break;
        }
        next();
        *x = 0;
        if (sign('('))
        {
            strcpy(x, words[i].type >= T_CHOICE ? word : "");
            next();
            need(')');
        }
        while (kind == 'a')
        {
            if (take("NEEDED"))
            {
                flags |= FF_NEEDED;
            }
            else if (take("UNIQUE"))
            {
                flags |= FF_UNIQUE;
            }
            else if (take("NOT") && take("NULL"))
            {
                flags |= FF_NEEDED;
            }
            else
            {
                fail("%s is not expected there.", word);
            }
        }
        if (!wrong && (field_new(t, b, words[i].type, x, flags) < 0 || (words[i].type == T_LINK && !table_named(x) && !complain("There is no table %s.", x))))
        {
            wrong = 1;
        }
    }
    while (!wrong && sign(','));
    need(')');
    for (i = 0; i < t->nf && !wrong; i++)
    {
        const char *a = at;
        int k = kind;
        char w[sizeof word];
        const char *was = text;
        strcpy(w, word);
        if (t->f[i].type == T_FORMULA && !formula_check(t, t->f[i].extra))
        {
            wrong = 1;
            break;
        }
        at = a;
        kind = k;
        text = was;
        strcpy(word, w);
    }
    if (wrong)
    {
        char keep[sizeof why];
        strcpy(keep, why);
        table_drop(t);
        strcpy(why, keep);
    }
    return done(0);
}

static RESULT *statement(void)
{
    if (take("SELECT"))
    {
        return question();
    }
    if (take("INSERT"))
    {
        return insert();
    }
    if (is("UPDATE") || is("DELETE"))
    {
        int away = is("DELETE");
        next();
        return update(away);
    }
    if (take("CREATE"))
    {
        return create();
    }
    if (take("DROP"))
    {
        TABLE *t;
        must("TABLE");
        t = the_table();
        if (t)
        {
            table_drop(t);
        }
        return done(0);
    }
    return fail(*word ? "A question begins with SELECT, not with %s." : "There is no question.", word);
}

RESULT *sql_run(const char *s)
{
    RESULT *r = NULL;
    text = at = s;
    wrong = 0;
    *why = 0;
    busy = 1;
    next();
    do
    {
        result_free(r);
        r = statement();
        if (!wrong && kind && kind != ';')
        {
            fail("%s is not expected there.", word);
        }
        while (sign(';'))
        {
        }
    }
    while (!wrong && kind);
    busy = 0;
    pool_free();
    if (wrong)
    {
        result_free(r);
        return NULL;
    }
    if (!r)
    {
        complain("There is not enough memory.", NULL);
    }
    return r;
}
