; SpIDE form
form chart "Chart" window 520 296 sizable remember
toolbar bar 0 0 72 24 "=PIE.IMG ~As a pie?\n=BARS.IMG ~As bars?" click=on_chart_bar
label l1 80 4 48 16 "Names:"
combo names 128 3 144 18 "" change=on_chart_what
label l2 288 4 56 16 "Values:"
combo values 344 3 144 18 "" change=on_chart_what
canvas picture 0 26 520 270 "" draw=on_chart_draw click=on_chart_click across=stretch down=stretch
