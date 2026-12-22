# ESLocalSquawks

EuroScope list of the local squawk range for the position you are logged in as. Codes that an aircraft is already wearing are crossed out, or dropped, so the next free code is the one you can see.

## Install

EuroScope is 32-bit. A built DLL is attached to the [v1.0.1 release](https://github.com/compunutter/ESLocalSquawks/releases/tag/v1.0.1). To build it yourself, use **Release | Win32** and load `bin\Win32\Release\ESLocalSquawks.dll`.

1. Other SET → Plug-ins → Load, and select `ESLocalSquawks.dll`.
2. Select **ESLocalSquawks** and move **Standard ES radar screen** (and any other scope you use) from *Forbidden to draw on types* to *Allowed to draw on types*.
3. Close the dialog and reopen the radar screen so the plugin can attach.

The list starts visible, at the top left of the scope. Drag it by the header. The position is stored in the ASR. The other choices are stored in the EuroScope settings file.

## The list

EuroScope's own lists can only hold flight plans. A tag item is 15 characters and cannot be struck through, so a squawk range does not fit. This plugin draws the list itself, in the EuroScope font and the usual black / green colours, and the options menu is a real EuroScope popup. Right-click the header, or left-click it without dragging, to open that menu.

The header is the only clickable part. The codes underneath do not take aircraft selects.

A code is in use when any radar target, correlated or not, is wearing it. The assigned flight-plan squawk is ignored. Squawks are octal: 7207 is followed by 7210, not 7208.

| Choice | Default |
|---|---|
| Used codes | Crossed out. Hide drops them, then "first 8" means the next 8 free |
| How many | All. Or the first 4, 6, 8, 10 or 12 |
| Columns | Two |

The header shows the matched position, the range, a `*` when the range was typed by hand, how many codes are still free, and `first 512` if the range was longer than the plugin will expand.

## Where the range comes from

EuroScope fills General Settings → Squawk interval from the logged-in position in the ESE `[POSITIONS]` line (the A-code start and end). Changing position loads that range again and wipes a number you only typed into the dialog. The plugin SDK cannot read the dialog, and the UK pack general settings do not store the interval either, so the plugin reads the same ESE fields.

It finds the ESE from `ControllerMyself().GetSectorFileName()` when that path exists, otherwise from the sector file named in the loaded `.prf` (the VATSIM-UK profile style, including `\..\Data\...` paths). A position change reloads it. The file is not re-read every frame.

Match is the login against the position name, or `prefix` / `middle` / `suffix`, with the position id and primary frequency used to break ties. A frequency on its own is not enough. An empty range (`::` in the ESE) is reported as no range.

If you have typed a different interval into the dialog and it was not saved anywhere, set it with `.lsq range`. `.lsq auto` follows the position again.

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
| `.lsq col 1` or `.lsq col 2` | One column or two |
| `.lsq range 7201 7277` | Use this range instead of the position. Also `7201-7277` |
| `.lsq auto` | Follow the connected position again |
| `.lsq reload` | Re-read the ESE now |
| `.lsq file <path>` | Use this ESE, or the `.ese` beside a sector file. The path keeps its case and may contain spaces |

## Build

Requires Visual Studio 2022 or 2026 with the C++ desktop workload. The project uses that install's own platform toolset (v143 or v145), not the old VS2019 v142 tools.

The EuroScope plugin header and import library are already in [ESLocalSquawks/sdk](ESLocalSquawks/sdk). You do not need a separate SDK install. EuroScope itself stopped shipping those files next to the program.

Open [ESLocalSquawks.sln](ESLocalSquawks.sln), choose **Release** and **Win32**, and build. Do not build x64: EuroScope will not load it.

The squawk-range logic has no Windows calls. `tests/squawk_test.cpp` compiles with `g++ -std=c++17`.
