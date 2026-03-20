CXX      = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -Iinclude
TARGET   = dbsi

SRCDIR   = src
SOURCES  = main.cpp \
           $(SRCDIR)/database.cpp \
           $(SRCDIR)/relation.cpp \
           $(SRCDIR)/lock_manager.cpp \
           $(SRCDIR)/wait_for_graph.cpp \
           $(SRCDIR)/transaction.cpp \
           $(SRCDIR)/command.cpp \
           $(SRCDIR)/parser.cpp

OBJECTS  = $(SOURCES:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $^

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c -o $@ $<

test: $(TARGET)
	@./tests/run_tests.sh

clean:
	rm -f $(TARGET) $(OBJECTS)

.PHONY: all clean test
