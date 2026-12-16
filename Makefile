# Linux: the simulator, its web server and the tests. Windows: build.bat (MSVC), or `make dll` (MinGW) to check it builds.
CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-parameter
CORE = src/board.cpp src/board_digger.cpp src/board_route.cpp src/board_works.cpp src/nav.cpp src/regrade.cpp src/board_roll.cpp src/roadcond.cpp src/board_fill.cpp src/board_site.cpp src/board_level.cpp src/manual.cpp src/team.cpp src/json.cpp
all: build/tests build/fleet_sim build/congest
src/web_page.cpp: web/index.html tools/embed.py
	python3 tools/embed.py web/index.html $@
build/tests: $(CORE) sim/sim.cpp sim/tests.cpp sim/tests_digger.inl src/*.h sim/*.h steady-loader/src/core.h
	@mkdir -p build && $(CXX) $(CXXFLAGS) -o $@ $(CORE) sim/sim.cpp sim/tests.cpp -lpthread
build/fleet_sim: $(CORE) sim/sim.cpp sim/main.cpp src/web.cpp src/web_page.cpp src/survey.cpp src/*.h sim/*.h steady-loader/src/core.h
	@mkdir -p build && $(CXX) $(CXXFLAGS) -o $@ $(CORE) sim/sim.cpp sim/main.cpp src/web.cpp src/web_page.cpp src/survey.cpp -lpthread
# the traffic benchmark: many machines close together (sim/congest.cpp)
build/congest: $(CORE) sim/sim.cpp sim/congest.cpp src/*.h sim/*.h steady-loader/src/core.h
	@mkdir -p build && $(CXX) $(CXXFLAGS) -o $@ $(CORE) sim/sim.cpp sim/congest.cpp -lpthread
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
