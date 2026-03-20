#include "lock_manager.h"
#include "transaction.h"

// ── request_lock ─────────────────────────────────────────────────────────────

Status LockManager::request_lock(const std::string& txn_id,
                                 LockType type,
                                 const ResourceKey& key,
                                 std::list<LCB>::iterator& lcb_out) {
    // TODO: implement
    // 1. Look up (or create) the RCB for `key` in lock_table_.
    // 2. Check if this txn already holds a lock on this key.
    //    - If active: return DONE.
    //    - If suspended: attempt to grant without changing queue position.
    // 3. Check for conflicts via has_conflict().
    // 4. If no conflict: create active LCB, add to queue, set lcb_out, return OK.
    //    - If EXCLUSIVE_ADD, also add to active_add_locks_.
    // 5. If conflict: build wait-for edges, run deadlock detection.
    //    - Deadlock found: roll back youngest txn (may be this one).
    //    - No deadlock: add suspended LCB to queue, return SUSPENDED.
    return Status::FAIL;
}

// ── upgrade_lock ─────────────────────────────────────────────────────────────

Status LockManager::upgrade_lock(std::list<LCB>::iterator& lcb) {
    // TODO: implement
    // Remove the shared lock and request a new exclusive lock placed after
    // all current shared locks in the queue.
    return Status::FAIL;
}

// ── release_lock ─────────────────────────────────────────────────────────────

Status LockManager::release_lock(std::list<LCB>::iterator& lcb) {
    // TODO: implement
    // 1. If EXCLUSIVE_ADD, remove from active_add_locks_.
    // 2. Remove LCB from the RCB queue.
    // 3. Remove wait-for graph edges for this txn if applicable.
    // 4. If RCB queue is now empty, optionally remove from lock_table_.
    return Status::FAIL;
}

// ── has_conflict ─────────────────────────────────────────────────────────────

bool LockManager::has_conflict(const std::string& txn_id,
                               LockType type,
                               const ResourceKey& key) {
    // TODO: implement
    // For tuple locks: check same-key conflicts using the compatibility matrix.
    // For EXCLUSIVE_ADD: also check predicate locks at R(a,*), R(*,b), R(*,*).
    // For PREDICATE: scan active_add_locks_ for any tuple within the range.
    return false;
}
