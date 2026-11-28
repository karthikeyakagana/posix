CXX := g++-15
CXXFLAGS := -std=gnu++17 -O2 -w
INCLUDES := -Iinclude
SRC := $(wildcard src/*.cpp)
OBJ := $(SRC:.cpp=.o)
BIN := shell

all : $(BIN)

$(BIN): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

src/%.o: src/%.cpp include/shell.hpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c -o $@ $<

clean:
	rm -f $(OBJ) $(BIN)

.PHONY: all clean