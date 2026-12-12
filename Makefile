# Makefile - builds the project with one command; recipe lines must start with a TAB.
CXX = g++ # the C++ compiler
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -pedantic # modern C++, optimised, with all useful warnings

planner: src/*.cpp src/*.h # rebuild when any source file changes
	@$(CXX) $(CXXFLAGS) src/main.cpp -o planner # compile the program

run: planner # "make run" builds then starts the menu
	@./planner # uses data/campus_small.txt

bench: planner # "make bench" prints the timing table
	@./planner --bench # generated data, no file needed

test: tests/test.cpp src/*.h # "make test" checks the required scenarios
	@$(CXX) $(CXXFLAGS) -g -fsanitize=address,undefined tests/test.cpp -o test_runner # sanitizers catch memory errors and leaks
	@./test_runner # run the checks

clean: # "make clean" removes built files
	@rm -f planner test_runner # delete them

.PHONY: run bench test clean # these are commands, not files
