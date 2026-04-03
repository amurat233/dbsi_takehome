#ifndef LOCK_MANAGER_H
#define LOCK_MANAGER_H

#include "common.h"
#include "wait_for_graph.h"

#include <list>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// Forward declarations
class Transaction;
class Database;

// Lock Control Block (LCB)

struct LCB
{
    std::string txn_id;
    ResourceKey key;
    LockType type;
    std::list<LCB> *parent_list;
};

class LockManager
{
public:
    LockManager();

    // Must be called before any deadlock-triggered rollback can occur.
    void set_database(Database *db) { db_ = db; }

    // Request a lock of the given type on `key` for the given transaction.
    // On success (immediate grant): sets lcb_out, returns OK.
    // On conflict with no deadlock: suspends, returns SUSPENDED.
    // On conflict with deadlock: rolls back youngest txn, may return OK or SUSPENDED or FAIL.
    // If lock already held by this txn: returns DONE.
    Status request_lock(Transaction &txn,
                        LockType type,
                        const ResourceKey &key,
                        std::list<LCB>::iterator &lcb_out);

    // Release a single lock. Caller (Transaction) iterates its own lock list.
    Status release_lock(std::list<LCB>::iterator &lcb);

    // Called after a transaction commits or rolls back to clean up WFG edges
    // and the internal txn pointer map.
    void transaction_finished(const std::string &tid);

    // Txns rolled back by deadlock detection. Caller checks & clears after
    // each command execution so it can erase them from its own txn map.
    const std::vector<std::string> &get_rolled_back_txns() const { return rolled_back_txns_; }
    void clear_rolled_back_txns() { rolled_back_txns_.clear(); }

private:
    std::unordered_map<ResourceKey, std::list<LCB>, ResourceKeyHash> lock_table_;

    // Built incrementally from request_lock() calls - maps txn ID to Transaction*.
    std::unordered_map<std::string, Transaction *> txns_;

    // Registry of active EXCLUSIVE_ADD locks for efficient predicate conflict checking.
    std::unordered_set<LCB *> add_locks_;

    WaitForGraph wfg_;
    Database *db_ = nullptr;
    std::vector<std::string> rolled_back_txns_;

    // Conflict detection: returns set of txn IDs holding conflicting locks.
    std::unordered_set<std::string> find_conflicts(const std::string &txn_id,
                                                   LockType type,
                                                   const ResourceKey &key);

    // Same-key: checks first LCB in the list for compatibility.
    void find_same_key_conflicts(const std::string &txn_id,
                                 LockType type,
                                 const ResourceKey &key,
                                 std::unordered_set<std::string> &out);

    // Cross-key: ADD vs predicate locks on overlapping ranges.
    void find_cross_key_conflicts(const std::string &txn_id,
                                  LockType type,
                                  const ResourceKey &key,
                                  std::unordered_set<std::string> &out);

    // Lock compatibility matrix. Returns true if `held` and `requested` are compatible.
    static bool compatible(LockType held, LockType requested);
};

#endif // LOCK_MANAGER_H
