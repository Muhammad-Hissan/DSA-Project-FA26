# Desktop app for macOS: "make run". On Windows use build.bat (see README.md).
CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra
INCLUDES = -I../src -Ithird_party/imgui -Ithird_party/imgui/backends -Ithird_party/glfw/include
IMGUI = imgui imgui_draw imgui_tables imgui_widgets backends/imgui_impl_glfw backends/imgui_impl_opengl3
APP = main map_view map_routes map_art panels incidents details reports

LIBS = third_party/glfw/lib-universal/libglfw3.a -framework Cocoa -framework IOKit -framework OpenGL
OUT = planner_gui

OBJECTS = $(patsubst %,build/%.o,$(APP)) $(patsubst %,build/imgui/%.o,$(IMGUI))

$(OUT): $(OBJECTS)
	$(CXX) $(OBJECTS) $(LIBS) -o $@

build/%.o: %.cpp app.h geometry.h text.h theme.h map.h $(wildcard ../src/*.h)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

build/imgui/%.o: third_party/imgui/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) -std=c++17 -O2 $(INCLUDES) -c $< -o $@

run: $(OUT)
	./$(OUT)

test: tests.cpp geometry.h text.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -g -fsanitize=address,undefined tests.cpp -o build/gui_tests
	./build/gui_tests

clean:
	rm -rf build $(OUT)

.PHONY: run test clean
