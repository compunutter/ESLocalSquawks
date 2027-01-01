# ESLocalSquawks

EuroScope list of the local squawk range for the position you are logged in as. Codes that are assigned to an aircraft, or that one is already wearing, are crossed out, or dropped, so the next free code is the one you can see.

![The squawk list with four codes crossed out](docs/list.png)

## Install

EuroScope is 32-bit. A built DLL is attached to the [latest release](https://github.com/compunutter/ESLocalSquawks/releases/latest). To build it yourself, use **Release | Win32** and load `bin\Win32\Release\ESLocalSquawks.dll`.

1. Other SET → Plug-ins → Load, and select `ESLocalSquawks.dll`.
2. Select **ESLocalSquawks** and move **Standard ES radar screen** (and any other scope you use) from *Forbidden to draw on types* to *Allowed to draw on types*.
3. Close the dialog and reopen the radar screen so the plugin can attach.

The list starts visible, at the top left of the scope. Drag it by the title bar. The position is stored in the ASR. The other choices are stored in the EuroScope settings file.

## The list

EuroScope's own lists can only hold flight plans. A tag item is 15 characters and cannot be struck through, so a squawk range does not fit. This plugin draws the list itself, with the title bar, colours and font of the ESMiniView and ESWebView windows. The options menu is a real EuroScope popup.

| Mouse | Effect |
|---|---|
| Menu button, or right-click on the title or ranges | Options |
| Arrow button, or double-click on the title | Collapse to the title bar, or expand. Collapsed, the title is the number of free codes |
| Cross button | Hide the list. `.lsq on` brings it back |
| Drag the title or the ranges | Move the list |

Under the title, each range is its own line, after its name if it has one, with how many codes are still free beside the first. A `*` on the last range means it was typed. `first 512` is shown when the range was longer than the plugin will expand. The position name is in the `.lsq` reply.

With more than one range, the codes of each range start on a new row, with a line between the ranges. "First 8" still counts across all of them.

The codes underneath are not clickable and do not take aircraft selects. To give one to an aircraft, see [Assigning a code](#assigning-a-code).

A code is in use when any radar target, correlated or not, is wearing it, or when any flight plan has it assigned, from a EuroScope list or any other way. So a code is crossed out as soon as it is given to a departure, before the pilot sets it. Squawks are octal: 7207 is followed by 7210, not 7208.

| Choice | Default |
|---|---|
| Used codes | Crossed out. Hide drops them, then "first 8" means the next 8 free |
| How many | All. Or the first 4, 6, 8, 10 or 12 |
| Columns | Four, which fills the width under the title bar. Or one or two |

![Two ranges, the first 8 free codes, two columns, and collapsed](docs/layouts.png)

From left to right: two ranges, the first 8 with used codes hidden, the first 10 in two columns, and collapsed.

## Editing the ranges

**Edit ranges...** in the options, or `.lsq settings`, opens the settings.

![The settings dialog with three named ranges](docs/settings.png)

- **Follow the position** uses the ranges of the sector file. Their codes are fixed, but you can name them.
- **Use my own ranges** replaces them with yours. The first time, they start as a copy of those of the position. Leave *To* empty for a single code.

A name belongs to the first and last code of its range, so it is there again whenever that range is. Your own ranges are kept while you follow the position.

## Assigning a code

The plugin adds the function **Assign squawk from local range** to EuroScope. To have it on the squawk in a EuroScope list, such as the departure list:

1. Open the settings of the list, and select the column with the assigned squawk.
2. Set its left or right button action to **ESLocalSquawks / Assign squawk from local range**.

Clicking the squawk of an aircraft then shows the local ranges, with how many codes each has left. Choose one, and the aircraft is assigned the first free code of it. The function works on a tag item too.

A code is free here when it is not crossed out in the list, so two departures do not get the same one. 7500, 7600 and 7700 are never given out. EuroScope refuses the code when another controller is tracking the aircraft, and the plugin says so in its chat tab.

## Where the range comes from

EuroScope fills General Settings → Squawk interval from the logged-in position in the ESE `[POSITIONS]` line (the A-code start and end). Changing position loads that range again and wipes a number you only typed into the dialog. The plugin SDK cannot read the dialog, and the UK pack general settings do not store the interval either, so the plugin reads the same ESE fields.

The official line has one start and one end. Extra squawk pairs written after that, and before the visibility latitude, are further ranges. `7200:7207:7210:7217:N051.08.51.000:...` is 7200–7207 and 7210–7217. A field that is not a squawk, including the visibility point, ends the list. An inverted pair does too.

It finds the ESE from `ControllerMyself().GetSectorFileName()` when that path exists, otherwise from the sector file named in the loaded `.prf` (the VATSIM-UK profile style, including `\..\Data\...` paths). A position change reloads it. The file is not re-read every frame.

Match is the login against the position name, or `prefix` / `middle` / `suffix`, with the position id and primary frequency used to break ties. A frequency on its own is not enough. An empty range (`::` in the ESE) is reported as no range.

If you have typed a different interval into the dialog and it was not saved anywhere, set it in the settings dialog or with `.lsq range`. Several ranges are a comma list, `.lsq range 7201-7207,7301-7310`, or paired codes without a comma, `.lsq range 7201 7207 7301 7310`. One code is `7201-7201`. The combined list still stops at 512 codes. `.lsq auto` follows the position again.

## Commands

Commands work with or without the leading dot. Replies go to the `ESLocalSquawks` chat tab.

| Command | Effect |
|---|---|
| `.lsq` | Show the current state |
| `.lsq on` / `.lsq off` | Show or hide the list |
| `.lsq hide` | Drop codes that are in use |
| `.lsq strike` or `.lsq cross` | Cross them out instead |
| `.lsq all` | Show the whole range |
| `.lsq 4` `6` `8` `10` `12` | Show only that many, from the start of the range |
| `.lsq col 1` `2` `4` | One, two or four columns |
| `.lsq range 7201 7277` | Use this range instead of the position. Also `7201-7277`. Several ranges: `7201-7207,7301-7310` or `7201 7207 7301 7310` |
| `.lsq auto` | Follow the connected position again |
| `.lsq settings` | Edit and name the ranges |
| `.lsq reload` | Re-read the ESE now |
| `.lsq file <path>` | Use this ESE, or the `.ese` beside a sector file. The path keeps its case and may contain spaces |
| `.lsq update` | Look for a new version, and open its page in your browser if there is one |
| `.lsq update off` / `.lsq update on` | Whether to look when EuroScope starts |

## New versions

When EuroScope starts, the plugin asks GitHub in the background which version is the latest, and says so in the `ESLocalSquawks` chat tab if there is a newer one. It downloads and replaces nothing by itself, and sends nothing about you or your EuroScope. If GitHub cannot be reached, it says nothing.

`.lsq update off` stops that. The choice is stored in the EuroScope settings file, like the others.

## Build

Requires Visual Studio 2022 or 2026 with the C++ desktop workload. The project uses that install's own platform toolset (v143 or v145), not the old VS2019 v142 tools.

The EuroScope plugin header and import library are already in [ESLocalSquawks/sdk](ESLocalSquawks/sdk). You do not need a separate SDK install. EuroScope itself stopped shipping those files next to the program.

Open [ESLocalSquawks.sln](ESLocalSquawks.sln), choose **Release** and **Win32**, and build. Do not build x64: EuroScope will not load it.

The squawk-range logic has no Windows calls. `tests/squawk_test.cpp` compiles with `g++ -std=c++17`. `tests/render_list.cpp` draws the list into bitmaps without EuroScope, including the pictures here. `tests/plugin_test.cpp` runs the plugin and its settings dialog against a stand-in for EuroScope. The commands to build them are at the top of each file.
