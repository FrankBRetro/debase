; SpIDE form
form report "Report" window 376 152
label l1 16 14 56 16 "Title:"
edit title 72 14 288 16 "" max=36
check group 16 40 344 16 "Headings from the first column"
check sums 16 60 344 16 "Add up the columns with numbers" checked
label l2 16 84 344 16 "Lines on a page (0: no pages):"
edit lines 264 84 40 16 "60" max=3
button show 16 120 160 16 "Show in TeXT" default click=on_report_show
button save 184 120 88 16 "Save..." click=on_report_save
button done 280 120 80 16 "Close" cancel close
