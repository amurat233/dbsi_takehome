#include "command.h"
#include "transaction.h"
#include "lock_manager.h"
#include "database.h"
#include "relation.h"

#include <iostream>
#include <set>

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
    Relation* rel = db_.get_relation(relation_name_);
    if (!rel) return Status::FAIL;

    for (; current_index_ < tuples_.size(); ++current_index_) {
        int a = tuples_[current_index_].first;
        int b = tuples_[current_index_].second;

        std::list<LCB>::iterator lcb;
        Status status = lm_.request_lock(txn_, LockType::EXCLUSIVE_ADD,
                                          ResourceKey{relation_name_, a, b}, lcb);
        if (status == Status::SUSPENDED) {
            txn_.add_lock(lcb);
            return Status::SUSPENDED;
        }
        if (status == Status::FAIL) return Status::FAIL;

        if (status == Status::OK)
            txn_.add_lock(lcb);

        Status ins = rel->insert(a, b);
        if (ins == Status::OK) {
            txn_.log_action(ActionType::ADD, relation_name_, a, b);
            ++tuples_added_;
        }
    }

    return Status::OK;
}

void AddCommand::print_result() const {
    std::cout << "Tuples added:" << std::endl;
    std::cout << tuples_added_ << std::endl;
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
    Relation* rel = db_.get_relation(relation_name_);
    if (!rel) return Status::FAIL;

    for (; current_index_ < tuples_.size(); ++current_index_) {
        int a = tuples_[current_index_].first;
        int b = tuples_[current_index_].second;

        std::list<LCB>::iterator lcb;
        Status status = lm_.request_lock(txn_, LockType::EXCLUSIVE_DELETE,
                                          ResourceKey{relation_name_, a, b}, lcb);
        if (status == Status::SUSPENDED) {
            txn_.add_lock(lcb);
            return Status::SUSPENDED;
        }
        if (status == Status::FAIL) return Status::FAIL;

        if (status == Status::OK)
            txn_.add_lock(lcb);

        Status del = rel->remove(a, b);
        if (del == Status::OK) {
            txn_.log_action(ActionType::DELETE, relation_name_, a, b);
            ++tuples_deleted_;
        }
    }

    return Status::OK;
}

void DeleteCommand::print_result() const {
    std::cout << "Tuples deleted:" << std::endl;
    std::cout << tuples_deleted_ << std::endl;
}

// ═════════════════════════════════════════════════════════════════════════════
// QueryIterator
// ═════════════════════════════════════════════════════════════════════════════

// Helper: check if a string is an integer constant (optional leading '-')
static bool is_integer(const std::string& s) {
    if (s.empty()) return false;
    size_t start = (s[0] == '-') ? 1 : 0;
    if (start == s.size()) return false;
    for (size_t i = start; i < s.size(); ++i)
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
    return true;
}

QueryIterator::QueryIterator(Transaction& txn,
                             LockManager& lm,
                             Database& db,
                             const std::vector<QueryAtom>& atoms)
    : txn_(txn), lm_(lm), db_(db), atoms_(atoms),
      cursors_(atoms.size()),
      bound_at_level_(atoms.size()) {
    // Pre-bind integer constants so they behave identically to variables
    for (const auto& atom : atoms_) {
        if (is_integer(atom.term1))
            bindings_[atom.term1] = std::stoi(atom.term1);
        if (is_integer(atom.term2))
            bindings_[atom.term2] = std::stoi(atom.term2);
    }
}

Status QueryIterator::next(std::map<std::string, int>& result_out) {
    int n = static_cast<int>(atoms_.size());

    while (level_ >= 0) {
        // Innermost level reached — output result
        if (level_ == n) {
            result_out = bindings_;
            --level_;
            unbind(bound_at_level_[level_]);
            bound_at_level_[level_].clear();
            ++cursors_[level_].pos;
            return Status::OK;
        }

        const QueryAtom& atom = atoms_[level_];

        // Cursor not yet opened at this level — request predicate lock and open
        if (!cursors_[level_].initialised) {
            std::list<LCB>::iterator lcb;
            Status status = lm_.request_lock(txn_, LockType::PREDICATE,
                                              predicate_key(atom), lcb);
            if (status == Status::SUSPENDED) {
                txn_.add_lock(lcb);
                return Status::SUSPENDED;
            }
            if (status == Status::FAIL) return Status::FAIL;
            if (status == Status::OK) txn_.add_lock(lcb);

            Relation* rel = db_.get_relation(atom.relation);
            if (!rel) return Status::FAIL;

            // Choose the best index based on which terms are bound
            auto it1 = bindings_.find(atom.term1);
            auto it2 = bindings_.find(atom.term2);
            if (it1 != bindings_.end()) {
                cursors_[level_].rows = rel->first_col_is(it1->second);
            } else if (it2 != bindings_.end()) {
                cursors_[level_].rows = rel->second_col_is(it2->second);
            } else {
                cursors_[level_].rows.clear();
                for (const auto& row : rel->get_all_tuples())
                    cursors_[level_].rows.push_back(const_cast<Row*>(&row));
            }
            cursors_[level_].pos = 0;
            cursors_[level_].initialised = true;
        }

        // Cursor exhausted — backtrack
        if (cursors_[level_].pos >= cursors_[level_].rows.size()) {
            cursors_[level_].initialised = false;
            --level_;
            if (level_ >= 0) {
                unbind(bound_at_level_[level_]);
                bound_at_level_[level_].clear();
                ++cursors_[level_].pos;
            }
            continue;
        }

        Row* row = cursors_[level_].rows[cursors_[level_].pos];

        // Request shared tuple lock
        std::list<LCB>::iterator lcb;
        Status status = lm_.request_lock(txn_, LockType::SHARED,
                                          tuple_key(atom, *row), lcb);
        if (status == Status::SUSPENDED) {
            txn_.add_lock(lcb);
            return Status::SUSPENDED;
        }
        if (status == Status::FAIL) return Status::FAIL;
        if (status == Status::OK) txn_.add_lock(lcb);

        // Skip deleted or inconsistent rows
        if (row->deleted || !consistent(atom, *row)) {
            ++cursors_[level_].pos;
            continue;
        }

        // Bind variables and descend
        bound_at_level_[level_].clear();
        bind(atom, *row, bound_at_level_[level_]);
        ++level_;
    }

    return Status::DONE;
}

// ═════════════════════════════════════════════════════════════════════════════
// QueryCommand
// ═════════════════════════════════════════════════════════════════════════════

QueryCommand::QueryCommand(Transaction& txn,
                           LockManager& lm,
                           Database& db,
                           const std::vector<QueryAtom>& atoms)
    : iter_(txn, lm, db, atoms) {
    // Build ordered list of unique variable names (non-constants)
    std::set<std::string> seen;
    for (const auto& atom : atoms) {
        if (!is_integer(atom.term1) && seen.insert(atom.term1).second)
            var_order_.push_back(atom.term1);
        if (!is_integer(atom.term2) && seen.insert(atom.term2).second)
            var_order_.push_back(atom.term2);
    }
}

Status QueryCommand::execute() {
    std::map<std::string, int> result;
    while (true) {
        Status s = iter_.next(result);
        if (s == Status::SUSPENDED) return Status::SUSPENDED;
        if (s == Status::FAIL) return Status::FAIL;
        if (s == Status::DONE) break;

        // Print variable values in query order, comma-separated
        for (size_t i = 0; i < var_order_.size(); ++i) {
            if (i > 0) std::cout << ",";
            std::cout << result.at(var_order_[i]);
        }
        std::cout << "\n";
        ++answer_count_;
    }
    return Status::OK;
}

void QueryCommand::print_result() const {
    std::cout << "Number of answers:" << std::endl;
    std::cout << answer_count_ << std::endl;
}

// ── Helpers ──────────────────────────────────────────────────────────────────

ResourceKey QueryIterator::predicate_key(const QueryAtom& atom) const {
    auto it1 = bindings_.find(atom.term1);
    auto it2 = bindings_.find(atom.term2);
    int c1 = (it1 != bindings_.end()) ? it1->second : INT_MIN;
    int c2 = (it2 != bindings_.end()) ? it2->second : INT_MIN;
    return {atom.relation, c1, c2};
}

ResourceKey QueryIterator::tuple_key(const QueryAtom& atom, const Row& row) const {
    return {atom.relation, row.col1, row.col2};
}

bool QueryIterator::consistent(const QueryAtom& atom, const Row& row) const {
    auto it1 = bindings_.find(atom.term1);
    if (it1 != bindings_.end() && it1->second != row.col1) return false;
    auto it2 = bindings_.find(atom.term2);
    if (it2 != bindings_.end() && it2->second != row.col2) return false;
    return true;
}

void QueryIterator::bind(const QueryAtom& atom, const Row& row,
                         std::vector<std::string>& newly_bound) {
    if (bindings_.find(atom.term1) == bindings_.end()) {
        bindings_[atom.term1] = row.col1;
        newly_bound.push_back(atom.term1);
    }
    if (bindings_.find(atom.term2) == bindings_.end()) {
        bindings_[atom.term2] = row.col2;
        newly_bound.push_back(atom.term2);
    }
}

void QueryIterator::unbind(const std::vector<std::string>& vars) {
    for (const auto& v : vars) {
        bindings_.erase(v);
    }
}
