# Design boards

The design boards are the UI spec. Build what a board shows. Only the owner's explicit changes override a board; those changes are listed below and in PS2-264 (`cNNN` = comment number).

The files are byte-exact copies of the published design canvas (`project/` folder, version 1797091886-7b23). Each board is 960x540. The boards use `{{name}}` placeholders and a `support.js` runtime from the canvas tool; `support.js` is not included, so the files do not render in a plain browser. Read them as source: the CSS values, the colour sets in the `data-dc-script` block and the sample data are the spec. `canvas.json` gives the board titles and positions.

## Boards

| File | Screen | Notes |
|---|---|---|
| `Home.dc.html` | Home, pinned apps | Carousel of pinned apps as cubes on a reflective floor. Overridden: cube tilt 8 degrees (c631), reflection is the cube mirrored in its base plane (c630), only the focused pin lifts 6 px (c634), floor shade ends halfway down (c630). |
| `HomeEmptyB.dc.html` | Home, nothing pinned | Empty state. |
| `Motion.dc.html` | Home motion: fade in, focus, launch | Followed where it disagrees with `Home.dc.html` (c609). Navigation durations halved by the owner (c712). |
| `AppsB.dc.html` | Apps grid | Overridden: no device rail; grid is full width with 7 columns; device filter is a "Devices" value row in the Triangle options menu (c655, c656). |
| `FilesB.dc.html` | Files, options menu open | Overridden: Left/Right move between rail and list, Up/Down inside a pane, no L2/R2 (c593); rail has no "All devices" row (c655); Sort row first in the menu (c704); hex viewer opens from the menu (c670). |
| `SettingsB.dc.html` | Settings, Display group | Overridden: groups Display, About this console, Power (c670, c704); Video row applies on Cross with Keep/Revert (c709); Picture position uses Left/Right per axis and Cross to switch axis, hint "Axis" (c704). Not built: Picture detail, Safe margin, Controller, App library (c701). |
| `ToolsB.dc.html` | Tools, hard disk manager | Overridden: the Tools section is removed. Console info and Power off moved to Settings; hex viewer and text editor open from the Files menu (c670). Hard disk manager is after the prototype (c662). |
| `ConfirmB.dc.html` | Confirm prompt | Used for Delete, Replace and Power off. |
| `HelpB.dc.html` | Help overlay | Rows are per screen (c675). |
| `VideoCheckB.dc.html` | Video mode check | Keep/Revert prompt with a 15 s timeout (c687). |
| `canvas.json` | Canvas layout | Board order, titles and positions. |

## Changes that apply to every board

| Change | Source |
|---|---|
| No explanatory sentences on screens; no bottom-strip hint that repeats the top-bar L1/R1 hints | c589 |
| Top bar sections have fixed-width slots | c594 |
| Names that do not fit marquee when their item is focused | c596 |
| Background stripes and scanlines removed; vignette kept but must be smooth (in progress) | c709, c729 |
| Default palette Steel; the other colour sets are Ice, Gunmetal and Cobalt | Boards, plan |
| App cubes use sharp flat-faced glass (EE-clipped panels), not the boards' CSS cube | c645, c648 |
