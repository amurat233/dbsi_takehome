#include "command.h"
#include "transaction.h"
#include "lock_manager.h"
#include "database.h"
#include "relation.h"

#include <iostream>

// ═════════════════════════════════════════════════════════════════════════════
// AddCommand
// ═════════════════════════════════════════════════════════════════════════════

AddCommand::AddCommand(Transaction& txn,
                       LockManager& lm,
                       Database& db,
                       const std::string& relation_name,
                       const std::vector<std::pair<int,int>>& tuples)
    : txn_(txn), lm_(lm), db_(db),
      relation_name_(relation_name), tuples_(tuples) {}

Status AddCommand::execute() {
    // TODO: implement
    // Loop from current_index_ through tuples_:
    //   1. request_lock(txn_, EXCLUSIVE_ADD, ResourceKey{relation_name_, a, b}, lcb_out)
    //   2. If SUSPENDED: save current_index_, return SUSPENDED.
    //   3. If OK: call relation.insert(a,b). If OK, log action on txn.
    //   4. Increment current_index_, tuples_added_ as appropriate.
    // Return OK when all tuples processed.
    return Status::FAIL;
}

// ═════════════════════════════════════════════════════════════════════════════
// DeleteCommand
// ═════════════════════════════════════════════════════════════════════════════

DeleteCommand::DeleteCommand(Transaction& txn,
                             LockManager& lm,
                             Database& db,
                             const std::string& relation_name,
                             const std::vector<std::pair<int,int>>& tuples)
    : txn_(txn), lm_(lm), db_(db),
      relation_name_(relation_name), tuples_(tuples) {}

Status DeleteCommand::execute() {
    // TODO: implement
    // Same structure as AddCommand but:
    //   - Request EXCLUSIVE_DELETE locks.
    //   - Call relation.remove(a,b).
    //   - Log DELETE actions for rollback.
    return Status::FAIL;
}

// ═════════════════════════════════════════════════════════════════════════════
// QueryIterator
// ═════════════════════════════════════════════════════════════════════════════

QueryIterator::QueryIterator(Transaction& txn,
                             LockManager& lm,
                             Database& db,
                             const std::vector<QueryAtom>& atoms)
    : txn_(txn), lm_(lm), db_(db), atoms_(atoms),
      cursors_(atoms.size()),
      bound_at_level_(atoms.size()) {
    // TODO: pre-bind constants in atoms to bindings_
}

Status QueryIterator::next(std::map<std::string, int>& result_out) {
    // TODO: implement the INLJ iterator from the report pseudocode.
    //
    // while (level_ >= 0):
    //   if level_ == n: result_out = bindings_, decrement level, advance cursor, return OK
    //   atom = atoms_[level_]
    //   if cursor not initialised:
    //     request predicate lock via predicate_key(atom)
    //     if SUSPENDED: return SUSPENDED
    //     open cursor via first_col_is / second_col_is / get_all_tuples
    //   if cursor at end: uninitialise, decrement level, unbind, advance, continue
    //   row = current row
    //   request shared lock via tuple_key(atom, row)
    //   if SUSPENDED: return SUSPENDED
    //   if deleted or inconsistent: advance, continue
    //   bind variables, increment level
    // return DONE (all results produced)
    return Status::DONE;
}

// ═════════════════════════════════════════════════════════════════════════════
// QueryCommand
// ═════════════════════════════════════════════════════════════════════════════

QueryCommand::QueryCommand(Transaction& txn,
                           LockManager& lm,
                           Database& db,
                           const std::vector<QueryAtom>& atoms)
    : iter_(txn, lm, db, atoms) {}

Status QueryCommand::execute() {
    // TODO: implement
    // Loop calling iter_.next(result):
    //   OK        → print the result tuple, increment answer_count_, continue
    //   SUSPENDED → return SUSPENDED (iterator state preserved for resume)
    //   DONE      → break out of loop, return OK
    //   FAIL      → return FAIL
    return Status::OK;
}

// ── Helpers ──────────────────────────────────────────────────────────────────

ResourceKey QueryIterator::predicate_key(const QueryAtom& atom) const {
    // TODO: implement
    // Build ResourceKey with INT_MIN for unbound terms.
    return {};
}

ResourceKey QueryIterator::tuple_key(const QueryAtom& atom, const Row& row) const {
    // TODO: implement
    return {};
}

bool QueryIterator::consistent(const QueryAtom& atom, const Row& row) const {
    // TODO: implement
    // Check that each term in the atom, if bound in bindings_, matches
    // the corresponding column value in the row.
    return true;
}

void QueryIterator::bind(const QueryAtom& atom, const Row& row,
                         std::vector<std::string>& newly_bound) {
    // TODO: implement
    // For each variable term in atom: if not yet in bindings_, add it
    // and record in newly_bound.
}

void QueryIterator::unbind(const std::vector<std::string>& vars) {
    for (const auto& v : vars) {
        bindings_.erase(v);
    }
}
