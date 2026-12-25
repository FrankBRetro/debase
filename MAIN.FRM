; SpIDE form
form main "Debase" window 624 300 sizable remember close=on_main_close done=on_main_done key=on_main_key drop=on_drop
toolbar bar 0 0 432 24 "=NEWROW.IMG ~New\n=FORM.IMG ~In a window\n=DELETE.IMG ~Delete\n=UNDO.IMG ~Undo\n-\n=SORT.IMG ~Sort\n-\n=TABLE.IMG ~New table\n=DESIGN.IMG ~Fields\n=QUERY.IMG ~Question\n-\n=REPORT.IMG ~Report\n=PIE.IMG ~Chart" click=on_bar across=stretch
label l1 440 5 40 16 "Find:" across=right
edit look 480 5 136 16 "" max=30 change=on_look across=right
table what 0 24 160 260 "Tables:17" change=on_what click=on_what_open down=stretch
grid data 160 24 464 260 "1 1 10" bar change=on_cell click=on_data_open across=stretch down=stretch
label line 8 284 608 16 "" across=stretch down=bottom
