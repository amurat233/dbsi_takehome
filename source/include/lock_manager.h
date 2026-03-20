#ifndef LOCK_MANAGER_H
#define LOCK_MANAGER_H

#include "common.h"
#include "wait_for_graph.h"

#include <list>
#include <string>
#include <unordered_map>
#include <vector>

// Forward declarations
class Transaction;

// ── Lock Control Block ───────────────────────────────────────────────────────

struct LCB {
    std::string txn_id;
    ResourceKey key;
    LockType    type;
    LockStatus  status;
};

// ── Resource Control Block ───────────────────────────────────────────────────

struct RCB {
    std::list<LCB> queue;
};

// ── Lock Manager ─────────────────────────────────────────────────────────────

class LockManager {
public:
    LockManager() = default;

    // Request a lock of the given type on `key` for transaction `txn_id`.
    // On success (immediate grant): sets lcb_out, returns OK.
    // On conflict with no deadlock: suspends, returns SUSPENDED.
    // On conflict with deadlock: rolls back youngest txn, may return OK or SUSPENDED or FAIL.
    // If lock already held by this txn: returns DONE.
    Status request_lock(const std::string& txn_id,
                        LockType type,
                        const ResourceKey& key,
                        std::list<LCB>::iterator& lcb_out);

    // Upgrade a SHARED lock to EXCLUSIVE_ADD or EXCLUSIVE_DELETE.
    Status upgrade_lock(std::list<LCB>::iterator& lcb);

    // Release a single lock. Caller (Transaction) iterates its own lock list.
    Status release_lock(std::list<LCB>::iterator& lcb);

    // Access to the wait-for graph (used by transaction manager for deadlock info)
    WaitForGraph& get_wait_for_graph() { return wfg_; }

private:
    std::unordered_map<ResourceKey, RCB, ResourceKeyHash> lock_table_;

    // Registry of all active EXCLUSIVE_ADD locks, for predicate conflict checks.
    std::vector<LCB*> active_add_locks_;

    WaitForGraph wfg_;

    // ── Internal helpers ─────────────────────────────────────────────────

    // Check whether granting `type` on `key` for `txn_id` conflicts with
    // any existing lock (both same-key and cross-key predicate checks).
    bool has_conflict(const std::string& txn_id,
                      LockType type,
                      const ResourceKey& key);
};

#endif // LOCK_MANAGER_H
