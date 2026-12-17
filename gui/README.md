# Desktop app

A window for the planner, built with Dear ImGui and GLFW. It calls the `Planner` class in `../src`
directly, so routing and allocation are exactly the terminal program's. Nothing in `../src` is changed.

## macOS

    cd gui
    make run      # build and open
    make test     # checks for the map maths

## Windows (not yet tested)

1. Install MinGW-w64 (for example through MSYS2) so that `g++` works in a command prompt.
2. Download `glfw-3.4.bin.WIN64.zip` from https://github.com/glfw/glfw/releases/tag/3.4 and copy its
   `lib-mingw-w64` folder into `gui\third_party\glfw\`.
3. In the `gui` folder run `build.bat`, then `planner_gui.exe`.

## Using it

| Where | What |
|---|---|
| Top bar | Evacuation order, undo, reports, save, weak paths |
| Left | Report an incident (at the selected place), teams, incident queue and dispatch |
| Map | Drag to move, scroll to zoom, click a place or path |
| Right | Selected place or path, unserved people, shelter gauges |

The map is an illustration in the palette `#F5F5F5 #C3DDDA #E97630 #F0A742 #BE5E3A #603B30`.
Rust ribbons are evacuation routes, one lane per destination shelter; the selected place's routes turn brown.
Dotted amber paths are congested, dashed orange hazardous, and a brown cross marks a blocked one.
Buildings turn amber when told to evacuate. Each figure on a shelter ground is about 25 people.
The map is flat with north up; "Tilted view" switches to the angled drawing.
Buildings that sit very close together are drawn slightly apart, so the picture is not to exact scale.

The AVL rotation demonstration is still only in the terminal program (menu 15).

## Files

`main.cpp` window and layout, `map_view.cpp` map and mouse, `map_routes.cpp` paths and ribbons,
`map_art.cpp` buildings and symbols, `panels.cpp` top bar and left side,
`details.cpp` right side, `reports.cpp` reports window, `geometry.h` map maths, `theme.h` colours.
Libraries and their licences are in `third_party/`.
