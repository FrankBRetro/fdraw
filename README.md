# FDraw

A drawing program for the Atari ST, STE, TT and Falcon: lines, boxes, ovals, polygons, texts and pictures that stay things, which can be moved, changed and
grouped, and are printed as sharp as the printer can. It runs in GEM windows under TOS, MultiTOS and the like, in every resolution from ST low on, and was made with SpIDE,
from the [spasm](https://github.com/FrankBRetro/spasm) project.

![FDraw with a chart from FSheet](docs/fdraw.png)

## Drawing

| | |
|---|---|
| the arrow | a click chooses, with Shift more of them, or drag a frame around them. Drag them to move; the eight squares change the size |
| line, box, round box, oval | drag. With Shift lines get straight, boxes square, ovals round |
| polygon | click its corners; a double click, Return or Esc ends it |
| freehand | draw with the button down |
| text | click, and type. A double click on a text changes it |

The lower part of the *Tools* window has the colours of lines and insides, patterns, widths, dashes, arrows and the size of texts, for what is chosen and for what
comes next. The arrow keys move what is chosen by one step of the grid, with Shift by a tenth of a millimetre.

*View > Tools* hides that window, which makes room in ST low, and *View > Theme* has other colours and buttons.

*Arrange* brings things to the front, groups, aligns, turns and mirrors them. *Undo* goes back twelve steps. Everything snaps to a grid of 5 mm; *Paper and grid*
and the *View* menu change that.

## Files and other programs

Drawings are texts that end in `.FDR`. FDraw also opens GEM metafiles (`.GEM`), takes them apart, and writes them. *Export* writes `.GEM` or `.PDF`.

The clipboard gets `SCRAP.GEM` for all programs, `SCRAP.FDR` for FDraw itself, and `SCRAP.TXT` if it is one text. *Paste* takes drawings such as the charts of FSheet,
texts, and pictures (`SCRAP.IMG`). Files can be dropped on a drawing: `.GEM` and `.IMG` go into it, others are opened. A picture stays a file of its own, so keep it
where it is.

## Scripts

STREX scripts reach FDraw at `FDRAW.1`. Places are tenths of a millimetre from the paper's top left corner.

| | |
|---|---|
| `LINE x0 y0 x1 y1`, `BOX`, `ROUND`, `OVAL` | a new thing, which is chosen then; the answer is its number |
| `POLYGON x y x y ...`, `CURVE x y ...`, `TEXT x y words` | |
| `PICTURE x y path`, `DRAWING x y path` | an `.IMG` or `.GEM` file |
| `LOOK LINE\|FILL\|PATTERN\|WIDTH\|DASH\|ARROW\|SIZE\|STYLE n` | for what is chosen, and what comes next. Colours are 0 to 15, -1 is none |
| `SELECT ALL\|NONE\|number ...`, `LIST` | chooses; the number, kind and box of each thing |
| `MOVE dx dy`, `FIT x0 y0 x1 y1`, `DELETE`, `GROUP`, `UNGROUP`, `FRONT`, `BACK` | what is chosen |
| `ALIGN LEFT\|MIDDLE\|RIGHT\|TOP\|CENTRE\|BOTTOM`, `TURN`, `MIRROR`, `FLIP` | |
| `UNDO`, `REDO`, `COPY`, `PASTE`, `PAPER width height`, `ZOOM percent` | |
| `NEW`, `OPEN path`, `SAVE [path]`, `EXPORT path` | |

and what every program with a port made with SpIDE knows: `GET`, `SET`, `CLICK`, `MENU`, `KEY`, `TYPE`, `FORMS`, `CONTROLS`, `ERROR`, `VERSION`, `QUIT`.

## Building

`make` in this folder, with the spasm project beside it (or `make SPASM=/where/it/is`). `FDRAW.PRG` is for every Atari, `FDRAW030.PRG` for a 68030 and up.
`make test` runs the tests on a simulated Atari. `FDRAW.PRJ` opens in SpIDE on the Atari too.

## Known limits

Texts use the system's font: on the screen it comes in few sizes, and looks like Courier in a PDF. Pictures are not part of a GEM file, where a crossed box stands
for them. Printing goes through the PDF or GEM file. **Tested in the simulator of the spasm project so far, not on an Atari.**

MIT licence, see LICENSE.
