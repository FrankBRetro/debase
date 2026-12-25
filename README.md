# Debase

A relational database for the Atari ST, STE, TT and Falcon. It runs in GEM windows under TOS, MultiTOS and the like, with 80 columns or more, and was made with SpIDE,
from the [spasm](https://github.com/FrankBRetro/spasm) project.

![Debase](docs/debase.png)

## Use

*File > Try with sample data* makes a small shop, in a file of its own: customers, products, orders, and the items in them.

The list on the left has the tables, and below them the questions that you have kept. Click into a cell and type; the empty line at the end of a table begins a new
record. *In a window* (^E) shows one record with all of its fields, and what belongs to it: a customer with the orders, say. A double click there leads on to that one,
and the button with the two boxes adds another. Page Up and Page Down go from record to record.

*Find* shows the records that have all of the words in them, *Sort* sorts by the column with the cursor, a second time the other way round. ^Z undoes the last change to a
record. Everything is saved a moment after it was changed.

### Fields

*Table > Fields...* (^T) says what a table has:

| Kind | |
|---|---|
| Text | up to 250 letters |
| Number, Money | `1,234.50` and `12,50` are understood; money has two decimal places |
| Date | `2026-12-25`, `25.12.2026`, `25/12/2026`, `today` |
| Yes/no | |
| Choice | one of a few words, `out;back;lost`. Typing the beginning is enough |
| Link | a record in another table. It shows that record's first field, and typing the beginning of it is enough |
| Formula | worked out from the others, also through links: `Pieces * Product.Price` |

A field can be needed, so that it must not be empty, or unique. If the kind of a field changes, what is in it is converted as far as possible.

### Questions

*New question...* (^U) puts simple ones together from boxes, and writes them in SQL, where they can go further. A question with a name is kept in the list on the left, and its answer
follows the tables.

```sql
SELECT "Order".Customer AS Customer, SUM(Amount) AS Total FROM Items GROUP BY Customer ORDER BY Total DESC
SELECT Number, Customer.Telephone, TODAY() - Ordered AS Days FROM Orders WHERE NOT Paid
SELECT c.Name, COUNT(o.id) FROM Customers c LEFT JOIN Orders o GROUP BY c.Name
```

- `SELECT [DISTINCT] ... FROM ... [LEFT] JOIN ... ON ... WHERE ... GROUP BY ... HAVING ... ORDER BY ... DESC LIMIT n`, `INSERT INTO`, `UPDATE`, `DELETE FROM`, `CREATE TABLE`, `DROP TABLE`
- A `JOIN` without `ON` follows the link between the tables, and a point goes through a link without any `JOIN`. `id` is a record's number. Names with spaces stand in `""`, texts in `''`.
- `= <> < <= > >=`, `AND OR NOT`, `LIKE 'a%'`, `HAS 'word'`, `IN (...)`, `BETWEEN ... AND ...`, `IS EMPTY`, `||` to put texts together. Capitals make no difference. A date plus a number is a date.
- `COUNT SUM AVG MIN MAX`, `UPPER LOWER LENGTH LEFT RIGHT MID`, `ROUND INT ABS`, `YEAR MONTH DAY MONTHOF TODAY`, `IF(condition, this, that)`, `FIRSTOF(a, b...)`: the first one that is not empty
- `CREATE TABLE Loans (Thing TEXT NEEDED, Who LINK(People), Worth MONEY, State CHOICE('out;back'), Due FORMULA('Since + 14'))`

### Reports, letters, charts

All of them take what the window shows. *Report* writes a text with headings, sums and pages, and opens it in TeXT. *Form letter...* takes a text with `{Name}`, `{Town}` and
`{Today}` in it, and writes it once for each line. *Chart...* draws a pie or bars.

## Files and other programs

A database is one file, `.DEB`, a text that is described at the top of `FILES.C`. *Import* makes a table of a `.CSV` file, and guesses the kinds of its fields; if there is a table with the
file's name already, the lines are added to it. *Export*, *Send to FSheet* and *Copy* give what is shown to other programs, and *Paste* takes a table from them.

## Scripts

With STREX, under MultiTOS, the port is `DEBASE.1`. A name with spaces stands in `""`.

| | |
|---|---|
| `SQL question` | the names, then the lines, with tabs between the columns; or how many records were changed |
| `VALUE question` | the first cell of the answer |
| `TABLES`, `FIELDS table`, `QUESTIONS` | a line each |
| `SHOW name [words]`, `SHOWN`, `LIST` | shows a table or question in the window; its name; its lines |
| `COUNT [table]` | records of the table, or lines in the window |
| `FIND table words` | number and first field of those that have them |
| `GET table id [field]`, `PUT table id field=value` | |
| `ADD table field=value\|field=value`, `DELETE table id`, `EDIT table id` | the answer to `ADD` is the number |
| `KEEP name question` | |
| `REPORT path [title]`, `LETTERS path pattern`, `CHART PIE\|BARS path` | from what is shown |
| `IMPORT path`, `EXPORT path`, `OPEN path`, `SAVE` | |

```rexx
options results
address 'DEBASE.1' 'VALUE SELECT SUM(Amount) FROM Items'
say 'Sold so far:' result
```

The port also knows what every program made with SpIDE does: `GET` of an object is `GET form.object` there, `SET`, `CLICK`, `MENU`, `KEY`, `TYPE`, `FORMS`, `CONTROLS`, `THEME`, `ERROR`,
`VERSION`, `QUIT`.

## Building

`make` in this folder, with the spasm project beside it (or `make SPASM=/where/it/is`). `DEBASE.PRG` is for every Atari, `DEBAS030.PRG` for a 68030 and up.
`make test` runs the tests on a simulated Atari. `DEBASE.PRJ` opens in SpIDE on the Atari too.

## Known limits

The whole database is in memory, and is written as a whole: it is for thousands of records, not for hundreds of thousands. 30 tables with 30 fields each, 40 questions.
Undo knows one step, and does not cover fields, tables and `UPDATE`. SQL has no questions inside questions, no `UNION`, and knows no other users.
**Tested in the simulator of the spasm project so far, not on an Atari.**

MIT licence, see LICENSE.
