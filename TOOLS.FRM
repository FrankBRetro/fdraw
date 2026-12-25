; SpIDE form
form tools "Tools" window 136 332 remember tool frame=title,close done=on_tools_done
toolbar what 4 4 128 56 "=SEL.IMG ~Choose?\n=LIN.IMG ~Line?\n=BOX.IMG ~Box?\n=RBX.IMG ~Round box?\n=OVL.IMG ~Oval?\n=PLY.IMG ~Polygon?\n=FRE.IMG ~Freehand?\n=ABC.IMG ~Text?" click=on_tool
label l1 4 64 128 16 "Lines:"
canvas lines 4 80 128 36 "" draw=colours_draw click=colours_click
label l2 4 120 128 16 "Inside:"
canvas fills 4 136 128 36 "" draw=colours_draw click=colours_click
combo pattern 4 178 128 16 "Full\nPattern 1\nPattern 2\nPattern 3\nPattern 4\nPattern 5\nPattern 6\nPattern 7\nPattern 8" change=on_look
combo width 4 202 128 16 "0.1 mm\n0.3 mm\n0.5 mm\n1 mm\n2 mm\n4 mm" change=on_look
combo dash 4 226 128 16 "Unbroken\nLong dashes\nDots\nDash and dot\nDashes" change=on_look
combo arrow 4 250 128 16 "No arrows\nAt the end\nAt the start\nAt both ends" change=on_look
label l3 4 276 40 16 "Text:"
spin size 48 276 84 16 "6 144 2" change=on_look
check bold 4 300 60 16 "Bold" click=on_look
check italic 72 300 60 16 "It." click=on_look
