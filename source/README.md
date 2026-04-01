# DBSI — Database Systems Implementation

A single-threaded database system simulating concurrent transactions with 2PL locking, predicate locks, and deadlock detection.

## Build

```
make
```

Produces the `dbsi` executable. Requires C++17.

## Run

```
./dbsi
```

Interactive REPL. Commands:

| Command | Description |
|---------|-------------|
| `BEGIN T1` | Start a new transaction |
| `ADD T1 R file.csv` | Insert tuples from CSV into relation R |
| `DELETE T1 R file.csv` | Soft-delete tuples in R matching CSV |
| `QUERY T1 R(X,Y), S(Y,Z)` | Indexed nested-loop join query |
| `RESUME T1` | Resume a suspended transaction |
| `COMMIT T1` | Commit transaction, release locks |
| `ROLLBACK T1` | Rollback transaction, undo changes |
| `QUIT` | Exit |

You can also pipe input:

```
./dbsi < tests/04_query_join.in
```

## Test

```
make test
```

Runs all 8 test scripts and diffs output against expected results. Tests are progressive — earlier tests exercise simpler features:

| # | Test | What it covers |
|---|------|---------------|
| 01 | errors | Unknown transaction error messages |
| 02 | import_commit | CSV parsing, relation insert, commit |
| 03 | import_rollback | Rollback undoes inserts, re-import works |
| 04 | query_join | Two-way indexed nested-loop join |
| 05 | delete_suspend | Delete blocked by held lock, resume after commit |
| 06 | query_suspend | Query suspended mid-evaluation, resumes correctly |
| 07 | predicate_lock | Phantom prevention via predicate locks |
| 08 | deadlock | Deadlock detection, youngest transaction rolled back |

Run a single test:

```
./tests/run_tests.sh 04
```

## Project structure

```
source/
├── main.cpp                 # REPL loop + command dispatch
├── include/
│   ├── common.h             # Shared types (Tuple, LockMode, etc.)
│   ├── relation.h           # Relation storage + index
│   ├── lock_manager.h       # 2PL lock table + predicate locks
│   ├── wait_for_graph.h     # Deadlock detection
│   ├── transaction.h        # Transaction state + undo log
│   ├── command.h            # AddCommand, DeleteCommand, QueryCommand
│   ├── parser.h             # CSV + query parsing
│   └── database.h           # Top-level database (relations + transactions)
├── src/
│   ├── relation.cpp
│   ├── lock_manager.cpp
│   ├── wait_for_graph.cpp
│   ├── transaction.cpp
│   ├── command.cpp
│   ├── parser.cpp
│   └── database.cpp
├── tests/
│   ├── run_tests.sh         # Test runner
│   ├── data/                # CSV files used by tests
│   ├── *.in                 # Test input scripts
│   └── *.expected           # Expected output
└── Makefile
```

## Recommended implementation order

[X] **parser.cpp** — CSV reading + query string parsing (no dependencies)
[X] **relation.cpp** — Insert, remove, index lookup (depends on common.h)
[X] **wait_for_graph.cpp** — Cycle detection (self-contained)
[X] **lock_manager.cpp** — Conflict checking, predicate locks, deadlock (depends on wait_for_graph)
[X] **transaction.cpp** — Commit/rollback with undo log (depends on lock_manager, relation)
[X] **command.cpp** — AddCommand, DeleteCommand (depends on lock_manager, relation, transaction)
[X] **command.cpp** — QueryIterator + QueryCommand (depends on everything)
[X] **main.cpp** — Wire it all together
