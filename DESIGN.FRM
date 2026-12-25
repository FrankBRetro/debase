; SpIDE form
form design "Fields" window 600 256 remember
label l1 16 12 56 16 "Table:"
edit name 72 12 192 16 "" max=24
button rename 272 12 72 16 "Rename" click=on_rename
table list 16 36 328 212 "Field:15\nKind:8\nMore:14" change=on_design_list
label l2 360 38 56 16 "Name:"
edit field 416 38 168 16 "" max=20
label l3 360 62 56 16 "Kind:"
combo kind 416 60 168 18 "Text\nNumber\nMoney\nDate\nYes/no\nChoice\nLink\nFormula" change=on_kind
label l4 360 86 224 16 ""
edit extra 360 106 224 16 "" max=28
edit extra2 360 124 224 16 "" max=28
combo target 360 106 224 18 "" hidden
check needed 360 150 224 16 "It must not be empty"
check unique 360 168 224 16 "It may be there only once"
button keep 360 192 104 16 "Keep" default click=on_keep
button add 480 192 104 16 "New" click=on_field_add
button up 360 212 104 16 "Up" click=on_field_up
button down 480 212 104 16 "Down" click=on_field_down
button delete 360 232 104 16 "Delete" click=on_field_delete
button done 480 232 104 16 "Close" cancel close
