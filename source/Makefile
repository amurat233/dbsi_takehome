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

# Lock manager unit tests
TEST_LM_SRC = tests/test_lock_manager.cpp \
              $(SRCDIR)/lock_manager.cpp \
              $(SRCDIR)/wait_for_graph.cpp \
              $(SRCDIR)/transaction.cpp \
              $(SRCDIR)/command.cpp \
              $(SRCDIR)/database.cpp \
              $(SRCDIR)/relation.cpp

test_lock_manager: $(TEST_LM_SRC)
	$(CXX) $(CXXFLAGS) -o $@ $^
	./test_lock_manager

clean:
	rm -f $(TARGET) $(OBJECTS) test_lock_manager

.PHONY: all clean test test_lock_manager
