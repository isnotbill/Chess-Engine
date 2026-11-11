EXE ?= engine
CXX ?= g++

SOURCES := $(wildcard src/*.cpp)
HEADERS := $(wildcard src/*.h)

CXXFLAGS := -std=c++20 -Wall -Wextra -Wshadow -pthread
LDFLAGS  := -pthread

ifeq ($(OS),Windows_NT)
    LDFLAGS += -static
endif

RELEASE_FLAGS := -O3 -march=native -flto=auto -DNDEBUG
DEBUG_FLAGS   := -O1 -g

.PHONY: all debug clean

all: $(EXE)

$(EXE): $(SOURCES) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(RELEASE_FLAGS) $(SOURCES) -o $@ $(LDFLAGS)

debug: $(SOURCES) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(DEBUG_FLAGS) $(SOURCES) -o $(EXE)-debug $(LDFLAGS)

clean:
	$(RM) $(EXE) $(EXE).exe $(EXE)-debug $(EXE)-debug.exe
