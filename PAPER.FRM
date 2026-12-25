; SpIDE form
form paper "Paper and grid" dialog 304 200 modal
label l1 16 16 72 16 "Paper:"
combo kind 96 16 192 16 "A5\nA4\nA3\nAnother size" change=on_paper_kind
radio tall 96 40 80 16 "Upright"
radio wide 184 40 104 16 "Across"
label l2 16 68 72 16 "Width:"
spin w 96 68 80 16 "10 1000 10"
label l3 184 68 40 16 "mm"
label l4 16 92 72 16 "Height:"
spin h 96 92 80 16 "10 1000 10"
label l5 184 92 40 16 "mm"
label l6 16 120 72 16 "Grid:"
combo grid 96 120 192 16 "1 mm\n2 mm\n2.5 mm\n5 mm\n10 mm"
button ok 48 164 96 16 "OK" default close
button cancel 160 164 96 16 "Cancel" cancel
