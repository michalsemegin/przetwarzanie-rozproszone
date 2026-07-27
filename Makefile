CXX      = mpic++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2
TARGET   = dowozy
SRCS     = main.cpp state.cpp
OBJS     = $(SRCS:.cpp=.o)

# Defaults for `make run` — override on the command line:
#   make run N=6 P=3 B=2
N ?= 4
P ?= 2
B ?= 2

.PHONY: all run clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

%.o: %.cpp state.h message.h
	$(CXX) $(CXXFLAGS) -c -o $@ $<

run: $(TARGET)
	mpirun -n $(N) ./$(TARGET) $(P) $(B)

clean:
	rm -f $(OBJS) $(TARGET)
