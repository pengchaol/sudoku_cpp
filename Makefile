# Sudoku Pro - Win32 GDI Sudoku
#
# Build with a MinGW-w64 toolchain (g++, mingw32-make or make) on PATH.
#
# Targets:
#   all    (default) build the game and the tests
#   game         build sudoku.exe
#   tests        build the test binaries
#   test         build and run the deterministic logic tests
#   run          build and launch the game
#   clean        remove build artifacts

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall
LDLIBS   ?= -lgdi32 -luser32
BINEXT   ?= .exe

GAME    := sudoku$(BINEXT)
LGT     := tests/logic_test$(BINEXT)
GRT     := tests/gridtest$(BINEXT)

.PHONY: all game tests test run clean

all: game tests

game: $(GAME)

$(GAME): sudoku.cpp
	$(CXX) $(CXXFLAGS) -o $@ $< $(LDLIBS) -mwindows

tests: $(LGT) $(GRT)

$(LGT): tests/logic_test.cpp
	$(CXX) $(CXXFLAGS) -o $@ $<

$(GRT): tests/gridtest.cpp
	$(CXX) $(CXXFLAGS) -o $@ $< $(LDLIBS)

test: $(LGT)
	./$(LGT)

run: $(GAME)
	./$(GAME)

clean:
	-rm -f $(GAME) $(LGT) $(GRT)
