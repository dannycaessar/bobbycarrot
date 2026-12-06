CXX ?= clang++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Isrc/core
CORE := $(wildcard src/core/*.cpp)
HDR := $(wildcard src/core/*.h)
PC := src/platform/pc/main.cpp

all: build/bobby_app

build/bobby_app: $(CORE) $(PC) $(HDR)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(CORE) $(PC) -o $@

build/fuzz: $(CORE) tests/fuzz.cpp $(HDR)
	@mkdir -p build
	$(CXX) -std=c++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Isrc/core $(CORE) tests/fuzz.cpp -o $@

fuzz: build/fuzz
	./build/fuzz BobbyCarrot.jar

clean:
	rm -rf build

.PHONY: all fuzz clean
