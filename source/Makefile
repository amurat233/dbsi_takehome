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

# Shared sources for bench (everything except main.cpp)
BENCH_SHARED_SRC = $(SRCDIR)/database.cpp \
                   $(SRCDIR)/relation.cpp \
                   $(SRCDIR)/lock_manager.cpp \
                   $(SRCDIR)/wait_for_graph.cpp \
                   $(SRCDIR)/transaction.cpp \
                   $(SRCDIR)/command.cpp \
                   $(SRCDIR)/parser.cpp
BENCH_SHARED_OBJ = $(BENCH_SHARED_SRC:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $^

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c -o $@ $<

test: $(TARGET)
	@./tests/run_tests.sh

# Benchmark driver — uses bench_main.cpp instead of main.cpp
dbsi_bench: bench_main.o $(BENCH_SHARED_OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^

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
	rm -f $(TARGET) dbsi_bench $(OBJECTS) bench_main.o test_lock_manager

.PHONY: all clean test test_lock_manager dbsi_bench
