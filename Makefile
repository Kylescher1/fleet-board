# Linux: the simulator, its web server and the tests. Windows: build.bat (MSVC), or `make dll` (MinGW) to check it builds.
CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-parameter
CORE = src/board.cpp src/board_digger.cpp src/board_route.cpp src/board_works.cpp src/nav.cpp src/regrade.cpp src/board_roll.cpp src/roadcond.cpp src/board_fill.cpp src/board_keepout.cpp src/board_wait.cpp src/board_site.cpp src/board_level.cpp src/manual.cpp src/team.cpp src/json.cpp
all: build/tests build/fleet_sim build/congest
src/web_page.cpp: web/index.html tools/embed.py
	python3 tools/embed.py web/index.html $@
# each source is compiled to its own object (build/obj/...), so `make -j` builds them side by side and ccache can keep them
OBJ ?= build/obj
o = $(patsubst %.cpp,$(OBJ)/%.o,$(1))
$(OBJ)/%.o: %.cpp
	@mkdir -p $(dir $@) && $(CXX) $(CXXFLAGS) -MMD -MP -c -o $@ $<
-include $(shell find $(OBJ) -name '*.d' 2>/dev/null)
build/tests: $(call o,$(CORE) sim/sim.cpp sim/tests.cpp)
	@mkdir -p build && $(CXX) $(CXXFLAGS) -o $@ $^ -lpthread
build/fleet_sim: $(call o,$(CORE) sim/sim.cpp sim/main.cpp src/web.cpp src/web_page.cpp src/survey.cpp)
	@mkdir -p build && $(CXX) $(CXXFLAGS) -o $@ $^ -lpthread
# the traffic benchmark: many machines close together (sim/congest.cpp)
build/congest: $(call o,$(CORE) sim/sim.cpp sim/congest.cpp)
	@mkdir -p build && $(CXX) $(CXXFLAGS) -o $@ $^ -lpthread
# what the board costs the game's thread over a long session (sim/perf.cpp)
build/perf: $(call o,$(CORE) sim/sim.cpp sim/perf.cpp)
	@mkdir -p build && $(CXX) $(CXXFLAGS) -o $@ $^ -lpthread
# a real site copied out of the running game (tools/snapshot.py), played without it (sim/scenario.cpp)
build/scenario: $(call o,$(CORE) sim/sim.cpp sim/scenario.cpp)
	@mkdir -p build && $(CXX) $(CXXFLAGS) -o $@ $^ -lpthread
congest: build/congest
	./build/congest
test: build/tests
	./build/tests
MINGW = x86_64-w64-mingw32-g++-posix
dll: build/fleet_board.dll
build/fleet_board.dll: $(CORE) src/web.cpp src/game.cpp src/web_page.cpp src/survey.cpp src/mod_truck.inl src/*.h
	@mkdir -p build && $(MINGW) -std=c++17 -O2 -Wall -Wno-missing-field-initializers -Wno-unused-parameter -shared -static -I sdk -o $@ $(CORE) src/web.cpp src/game.cpp src/web_page.cpp src/survey.cpp -lws2_32 -Wl,--kill-at
clean:
	rm -rf build
.PHONY: all test dll clean congest
# the game glue (src/game.cpp) built for Linux against a fake 5c25 site: tools/glue_test/run.sh runs a job through it
build/fake_game: tools/glue_test/fake_game.cpp src/game.cpp $(CORE) src/web.cpp src/web_page.cpp src/survey.cpp src/mod_truck.inl src/*.h
	@mkdir -p build && $(CXX) $(CXXFLAGS) -Wno-unused-parameter -I tools/glue_test/shim -I sdk -I src -o $@ tools/glue_test/fake_game.cpp src/game.cpp $(CORE) src/web.cpp src/web_page.cpp src/survey.cpp -lpthread
