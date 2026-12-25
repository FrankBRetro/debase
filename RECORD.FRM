; SpIDE form
form record "Record" window 480 160 close=on_record_close key=on_record_key
toolbar bar 0 0 480 24 "=LEFT.IMG ~The one before\n=RIGHT.IMG ~The next one\n-\n=NEW.IMG ~New record\n=DELETE.IMG ~Delete it\n-\n=LINK.IMG ~Add a record that belongs to this one" click=on_record_bar across=stretch
table related 16 40 448 72 "Belongs to it:14\nRecord:36" click=on_related
label said 16 116 448 16 ""
button save 16 136 96 16 "Save" default click=on_record_save
button done 368 136 96 16 "Close" cancel click=on_record_done
