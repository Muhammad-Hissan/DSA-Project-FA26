@echo off
rem Windows build with MinGW-w64 g++. Run from the gui folder. See README.md.
if not exist third_party\glfw\lib-mingw-w64\libglfw3.a (
  echo Missing third_party\glfw\lib-mingw-w64\libglfw3.a - see README.md
  exit /b 1
)
g++ -std=c++17 -O2 -I..\src -Ithird_party\imgui -Ithird_party\imgui\backends -Ithird_party\glfw\include ^
  main.cpp map_view.cpp map_routes.cpp map_art.cpp panels.cpp incidents.cpp details.cpp reports.cpp ^
  third_party\imgui\imgui.cpp third_party\imgui\imgui_draw.cpp third_party\imgui\imgui_tables.cpp third_party\imgui\imgui_widgets.cpp ^
  third_party\imgui\backends\imgui_impl_glfw.cpp third_party\imgui\backends\imgui_impl_opengl3.cpp ^
  third_party\glfw\lib-mingw-w64\libglfw3.a -lopengl32 -lgdi32 -limm32 -static -o planner_gui.exe
if errorlevel 1 exit /b 1
echo Built planner_gui.exe
