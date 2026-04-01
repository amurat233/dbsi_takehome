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

// ── Lock Control Block ───────────────────────────────────────────────────────

struct LCB
{
    std::string txn_id;
    ResourceKey key;
    LockType type;
    LockStatus status;
    size_t seq;  // Global sequence number — used to enforce cross-key fairness.
};

// ── Lock Manager ─────────────────────────────────────────────────────────────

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

    // Upgrade a SHARED lock to EXCLUSIVE_ADD or EXCLUSIVE_DELETE.
    Status upgrade_lock(std::list<LCB>::iterator &lcb);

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

    // Built incrementally from request_lock() calls — maps txn ID to Transaction*.
    std::unordered_map<std::string, Transaction *> txns_;

    // Registry of all active EXCLUSIVE_ADD locks, for predicate conflict checks.
    std::vector<LCB *> active_add_locks_;

    // Registry of ALL EXCLUSIVE_ADD locks (active + suspended), for cross-key
    // starvation prevention.  A predicate lock with a higher seq than a
    // suspended add lock will not be granted.
    std::vector<LCB *> all_add_locks_;

    // Monotonic counter assigned to each new LCB for cross-key ordering.
    size_t next_seq_ = 0;

    WaitForGraph wfg_;
    Database *db_ = nullptr;
    std::vector<std::string> rolled_back_txns_;

    // ── Conflict detection helpers ────────────────────────────────────────

    // Returns the set of txn IDs with conflicting locks.
    // `stop_at` limits same-key queue scanning (pass queue.end() for new requests).
    std::unordered_set<std::string> find_conflicts(const std::string &txn_id,
                                                    LockType type,
                                                    const ResourceKey &key,
                                                    std::list<LCB>::const_iterator stop_at,
                                                    size_t req_seq);

    // Same-key conflicts: walks the queue for `key` up to (but not including)
    // `stop_at`, checking the compatibility matrix against ALL locks (active +
    // suspended) from other txns.  This enforces queue-order fairness.
    // Pass queue.end() to check the entire queue (for new lock requests).
    void find_same_key_conflicts(const std::string &txn_id,
                                  LockType type,
                                  const ResourceKey &key,
                                  std::unordered_set<std::string> &out,
                                  std::list<LCB>::const_iterator stop_at);

    // Cross-key conflicts: ADD vs predicate locks, PREDICATE vs active adds.
    // Also checks suspended cross-key locks with lower seq for starvation prevention.
    void find_cross_key_conflicts(const std::string &txn_id,
                                   LockType type,
                                   const ResourceKey &key,
                                   std::unordered_set<std::string> &out,
                                   size_t req_seq);

    // Lock compatibility matrix. Returns true if `held` and `requested` are compatible.
    static bool compatible(LockType held, LockType requested);
};

#endif // LOCK_MANAGER_H
