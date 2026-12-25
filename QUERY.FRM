; SpIDE form
form query "Question" window 616 336 remember
label l1 16 12 48 16 "From:"
combo from 64 10 168 18 "" change=on_from
label l2 16 34 216 16 "Show (Shift: several):"
table fields 16 52 216 96 ""
label l3 248 12 48 16 "Where:"
combo f1 304 10 136 18 "" change=on_ask
combo o1 448 10 72 18 "=\n<>\n<\n<=\n>\n>=\nhas\nis empty\nis filled" change=on_ask
edit v1 528 12 72 16 "" max=9
label l4 248 36 48 16 "and:"
combo f2 304 34 136 18 "" change=on_ask
combo o2 448 34 72 18 "=\n<>\n<\n<=\n>\n>=\nhas\nis empty\nis filled" change=on_ask
edit v2 528 36 72 16 "" max=9
label l5 248 66 48 16 "Sort:"
combo sort 304 64 136 18 "" change=on_ask
check down 448 66 152 16 "Biggest first"
label l6 248 90 48 16 "Per:"
combo per 304 88 136 18 "" change=on_ask
combo sum 448 88 152 18 "" change=on_ask
button write 304 124 296 18 "Write the question for this" click=on_write
label l7 16 156 584 16 "The question, in SQL:"
edit s1 16 176 584 16 "" max=72
edit s2 16 194 584 16 "" max=72
edit s3 16 212 584 16 "" max=72
edit s4 16 230 584 16 "" max=72
edit s5 16 248 584 16 "" max=72
label said 16 272 584 16 ""
button run 16 304 88 16 "Ask" default click=on_run
label l8 128 304 48 16 "Name:"
edit name 176 304 176 16 "" max=20
button keep 368 304 88 16 "Keep" click=on_keep_query
button done 512 304 88 16 "Close" cancel close
