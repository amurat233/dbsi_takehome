#ifndef COMMAND_H
#define COMMAND_H

#include "common.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

// Forward declarations
class Transaction;
class LockManager;
class Database;
class Relation;
struct Row;

// ── QueryAtom ────────────────────────────────────────────────────────────────
// One atom in a conjunctive query, e.g.  R(x, 3)  →  { "R", "x", "3" }
// Terms are strings: if parseable as int → constant, otherwise → variable.

struct QueryAtom {
    std::string relation;
    std::string term1;
    std::string term2;
};

// ── Command (abstract base) ──────────────────────────────────────────────────

class Command {
public:
    virtual ~Command() = default;

    // Execute (or resume) the command.  Returns:
    //   OK        – command completed successfully
    //   SUSPENDED – blocked on a lock, state preserved for later resume
    //   FAIL      – unrecoverable error
    virtual Status execute() = 0;
    virtual void print_result() const {}
};

// ── AddCommand ───────────────────────────────────────────────────────────────
// Reads tuples from a CSV file and inserts them into a relation, acquiring
// EXCLUSIVE_ADD locks one tuple at a time.  Supports suspension & resumption.

class AddCommand : public Command {
public:
    AddCommand(Transaction& txn,
               LockManager& lm,
               Database& db,
               const std::string& relation_name,
               const std::vector<std::pair<int,int>>& tuples);

    Status execute() override;
    void print_result() const override;

    int get_tuples_added() const { return tuples_added_; }

private:
    Transaction& txn_;
    LockManager& lm_;
    Database& db_;
    std::string relation_name_;
    std::vector<std::pair<int,int>> tuples_;

    size_t current_index_ = 0;   // resume point
    int tuples_added_ = 0;
};

// ── DeleteCommand ────────────────────────────────────────────────────────────
// Reads tuples from a CSV file and marks them as deleted, acquiring
// EXCLUSIVE_DELETE locks one tuple at a time.  Supports suspension & resumption.

class DeleteCommand : public Command {
public:
    DeleteCommand(Transaction& txn,
                  LockManager& lm,
                  Database& db,
                  const std::string& relation_name,
                  const std::vector<std::pair<int,int>>& tuples);

    Status execute() override;
    void print_result() const override;

    int get_tuples_deleted() const { return tuples_deleted_; }

private:
    Transaction& txn_;
    LockManager& lm_;
    Database& db_;
    std::string relation_name_;
    std::vector<std::pair<int,int>> tuples_;

    size_t current_index_ = 0;   // resume point
    int tuples_deleted_ = 0;
};

// ── QueryIterator ────────────────────────────────────────────────────────────
// Pure iterator over query results via index nested loop joins.
// Each call to next() produces one result tuple or signals suspension/done.

class QueryIterator {
public:
    QueryIterator(Transaction& txn,
                  LockManager& lm,
                  Database& db,
                  const std::vector<QueryAtom>& atoms);

    // Advance to the next result.  Returns:
    //   OK        – result_out contains the next answer
    //   SUSPENDED – blocked on a lock, state preserved for later next() call
    //   DONE      – no more results
    //   FAIL      – error
    Status next(std::map<std::string, int>& result_out);

private:
    Transaction& txn_;
    LockManager& lm_;
    Database& db_;
    std::vector<QueryAtom> atoms_;

    int level_ = 0;

    // Variable bindings: variable name → bound integer value
    std::map<std::string, int> bindings_;

    // Per-level state for the nested loop cursors
    struct CursorState {
        bool initialised = false;
        std::vector<Row*> rows;     // the set of rows being iterated
        size_t pos = 0;             // current position in rows
    };
    std::vector<CursorState> cursors_;

    // Track which variables were bound at each level (for unbinding on backtrack)
    std::vector<std::vector<std::string>> bound_at_level_;

    // ── Helpers ──────────────────────────────────────────────────────────

    // Build a predicate ResourceKey for the given atom based on current bindings.
    ResourceKey predicate_key(const QueryAtom& atom) const;

    // Build a tuple ResourceKey for a specific row matched by the given atom.
    ResourceKey tuple_key(const QueryAtom& atom, const Row& row) const;

    // Check if a row is consistent with current bindings.
    bool consistent(const QueryAtom& atom, const Row& row) const;

    // Extend bindings for the given atom and row; record which vars were bound.
    void bind(const QueryAtom& atom, const Row& row, std::vector<std::string>& newly_bound);

    // Remove bindings for the given variable names.
    void unbind(const std::vector<std::string>& vars);
};

// ── QueryCommand ─────────────────────────────────────────────────────────────
// Command that drives a QueryIterator, printing results as they are produced.
// Handles suspension by preserving the iterator state.

class QueryCommand : public Command {
public:
    QueryCommand(Transaction& txn,
                 LockManager& lm,
                 Database& db,
                 const std::vector<QueryAtom>& atoms);

    Status execute() override;
    void print_result() const override;

    int get_answer_count() const { return answer_count_; }

private:
    QueryIterator iter_;
    std::vector<std::string> var_order_;   // unique variables in query order
    int answer_count_ = 0;
};

#endif // COMMAND_H
