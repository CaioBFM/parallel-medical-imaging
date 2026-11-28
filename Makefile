CXX := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -pedantic

SRC := $(wildcard src/*.cpp)
TARGET := log-paralelo

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) $^ -o $@

clean:
	rm -f $(TARGET)
