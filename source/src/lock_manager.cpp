#include "lock_manager.h"
#include "transaction.h"
#include "database.h"

#include <algorithm>
#include <iostream>

// ── Constructor ──────────────────────────────────────────────────────────────

LockManager::LockManager()
{
    // Set the WFG age comparator: "a is younger than b" iff a was created later.
    wfg_.set_age_comparator([this](const std::string &a, const std::string &b) -> bool
                            {
        auto a_it = txns_.find(a);
        auto b_it = txns_.find(b);
        if (a_it == txns_.end() || b_it == txns_.end()) return false;
        return a_it->second->get_start_time() > b_it->second->get_start_time(); });
}

// ── Compatibility matrix ─────────────────────────────────────────────────────
//
//  Held ↓ \ Req →  | SHARED | EXCL_ADD | EXCL_DEL | PREDICATE
//  SHARED           |   Y    |    N     |    N     |    Y
//  EXCL_ADD         |   N    |    N     |    N     |    N
//  EXCL_DEL         |   N    |    N     |    N     |    Y
//  PREDICATE        |   Y    |    N     |    Y     |    Y

bool LockManager::compatible(LockType held, LockType requested)
{
    if (held == LockType::SHARED)
        return requested == LockType::SHARED || requested == LockType::PREDICATE;
    if (held == LockType::EXCLUSIVE_ADD)
        return false;
    if (held == LockType::EXCLUSIVE_DELETE)
        return requested == LockType::PREDICATE;
    if (held == LockType::PREDICATE)
        return requested == LockType::SHARED ||
               requested == LockType::EXCLUSIVE_DELETE ||
               requested == LockType::PREDICATE;
    return false;
}

// ── Conflict detection ──────────────────────────────────────────────────────

void LockManager::find_same_key_conflicts(const std::string &txn_id,
                                           LockType type,
                                           const ResourceKey &key,
                                           std::unordered_set<std::string> &out,
                                           std::list<LCB>::const_iterator stop_at)
{
    auto it = lock_table_.find(key);
    if (it == lock_table_.end()) return;

    // Walk the queue up to stop_at, checking ALL locks (active + suspended)
    // from other txns. This enforces queue-order fairness — a new SHARED
    // request won't jump ahead of a suspended EXCLUSIVE request.
    for (auto lcb_it = it->second.cbegin(); lcb_it != stop_at; ++lcb_it)
    {
        if (lcb_it->txn_id != txn_id && !compatible(lcb_it->type, type))
        {
            out.insert(lcb_it->txn_id);
        }
    }
}

void LockManager::find_cross_key_conflicts(const std::string &txn_id,
                                            LockType type,
                                            const ResourceKey &key,
                                            std::unordered_set<std::string> &out,
                                            size_t req_seq)
{
    if (type == LockType::EXCLUSIVE_ADD)
    {
        // An ADD on R(a,b) conflicts with active predicate locks at R(a,*), R(*,b), R(*,*)
        ResourceKey pred_keys[3] = {
            {key.rel, key.col1, INT_MIN},
            {key.rel, INT_MIN, key.col2},
            {key.rel, INT_MIN, INT_MIN}};

        for (const auto &pk : pred_keys)
        {
            auto it = lock_table_.find(pk);
            if (it == lock_table_.end()) continue;

            for (const auto &lcb : it->second)
            {
                if (lcb.txn_id != txn_id &&
                    lcb.status == LockStatus::ACTIVE &&
                    lcb.type == LockType::PREDICATE)
                {
                    out.insert(lcb.txn_id);
                }
            }
        }

        // Also check suspended predicate locks that arrived before us (lower seq).
        // This prevents predicate lock starvation of ADD requests.
        for (const auto &pk : pred_keys)
        {
            auto it = lock_table_.find(pk);
            if (it == lock_table_.end()) continue;

            for (const auto &lcb : it->second)
            {
                if (lcb.txn_id != txn_id &&
                    lcb.status == LockStatus::SUSPENDED &&
                    lcb.type == LockType::PREDICATE &&
                    lcb.seq < req_seq)
                {
                    out.insert(lcb.txn_id);
                }
            }
        }
    }
    else if (type == LockType::PREDICATE)
    {
        // Conflicts with active EXCLUSIVE_ADD locks within range
        for (const auto *lcb : active_add_locks_)
        {
            if (lcb->txn_id == txn_id) continue;
            if (lcb->key.rel != key.rel) continue;

            bool col1_match = (key.col1 == INT_MIN || key.col1 == lcb->key.col1);
            bool col2_match = (key.col2 == INT_MIN || key.col2 == lcb->key.col2);

            if (col1_match && col2_match)
                out.insert(lcb->txn_id);
        }

        // Also check suspended EXCLUSIVE_ADD locks that arrived before us (lower seq).
        // This prevents ADD starvation by new predicate locks.
        for (const auto *lcb : all_add_locks_)
        {
            if (lcb->txn_id == txn_id) continue;
            if (lcb->status == LockStatus::ACTIVE) continue; // already covered above
            if (lcb->key.rel != key.rel) continue;

            bool col1_match = (key.col1 == INT_MIN || key.col1 == lcb->key.col1);
            bool col2_match = (key.col2 == INT_MIN || key.col2 == lcb->key.col2);

            if (col1_match && col2_match && lcb->seq < req_seq)
                out.insert(lcb->txn_id);
        }
    }
}

std::unordered_set<std::string> LockManager::find_conflicts(const std::string &txn_id,
                                                              LockType type,
                                                              const ResourceKey &key,
                                                              std::list<LCB>::const_iterator stop_at,
                                                              size_t req_seq)
{
    std::unordered_set<std::string> conflicts;
    find_same_key_conflicts(txn_id, type, key, conflicts, stop_at);
    find_cross_key_conflicts(txn_id, type, key, conflicts, req_seq);
    return conflicts;
}

// ── request_lock ─────────────────────────────────────────────────────────────

Status LockManager::request_lock(Transaction &txn,
                                 LockType type,
                                 const ResourceKey &key,
                                 std::list<LCB>::iterator &lcb_out)
{
    const std::string &tid = txn.get_tid();
    txns_[tid] = &txn;

    // ── 1. Check if this txn already holds the same lock on this key ─────

    auto table_it = lock_table_.find(key);
    if (table_it != lock_table_.end())
    {
        for (auto it = table_it->second.begin(); it != table_it->second.end(); ++it)
        {
            if (it->txn_id == tid && it->type == type)
            {
                if (it->status == LockStatus::ACTIVE)
                {
                    // Already granted — nothing to do
                    lcb_out = it;
                    return Status::DONE;
                }

                // Suspended — re-check if conflicts before this position have cleared
                auto conflicts = find_conflicts(tid, type, key, it, it->seq);
                if (conflicts.empty())
                {
                    it->status = LockStatus::ACTIVE;
                    if (type == LockType::EXCLUSIVE_ADD)
                        active_add_locks_.push_back(&(*it));
                    lcb_out = it;
                    return Status::OK;
                }

                // Still conflicted, remain suspended
                lcb_out = it;
                return Status::SUSPENDED;
            }
        }
    }

    // ── 2. Check for conflicts ───────────────────────────────────────────
    // New lock goes at end of queue, so check all existing entries.
    // Assign a sequence number now so cross-key fairness checks work.

    size_t seq = next_seq_++;
    auto &queue = lock_table_[key]; // creates empty list if absent
    auto conflicts = find_conflicts(tid, type, key, queue.end(), seq);

    if (conflicts.empty())
    {
        // Grant immediately
        queue.push_back({tid, key, type, LockStatus::ACTIVE, seq});
        lcb_out = std::prev(queue.end());
        if (type == LockType::EXCLUSIVE_ADD)
        {
            active_add_locks_.push_back(&(*lcb_out));
            all_add_locks_.push_back(&(*lcb_out));
        }
        return Status::OK;
    }

    // ── 3. Conflict: add WFG edges and check for deadlock ────────────────

    for (const auto &holder : conflicts)
        wfg_.add_edge(tid, holder);

    std::string youngest;
    if (wfg_.detect_cycle(tid, youngest))
    {
        // Deadlock detected — roll back the youngest transaction in the cycle
        std::cout << "A deadlock was detected, and transaction "
                  << youngest << " was rolled back." << std::endl;

        if (youngest == tid)
        {
            // We are the victim — caller must handle cleanup
            wfg_.remove_edges_for(tid);
            return Status::FAIL;
        }

        // Roll back someone else
        auto victim_it = txns_.find(youngest);
        if (victim_it != txns_.end())
        {
            Transaction *victim = victim_it->second;
            victim->rollback(*this, *db_);
            // transaction_finished() is called by rollback, which cleans up
            // wfg_ and txns_ for the victim.
            rolled_back_txns_.push_back(youngest);
        }

        // Re-check: the victim's locks are gone, can we grant now?
        // Note: must re-acquire queue reference — rollback may have erased
        // the old entry from lock_table_ if the victim held the only lock.
        wfg_.remove_edges_for(tid);
        auto &queue2 = lock_table_[key];
        conflicts = find_conflicts(tid, type, key, queue2.end(), seq);

        if (conflicts.empty())
        {
            queue2.push_back({tid, key, type, LockStatus::ACTIVE, seq});
            lcb_out = std::prev(queue2.end());
            if (type == LockType::EXCLUSIVE_ADD)
            {
                active_add_locks_.push_back(&(*lcb_out));
                all_add_locks_.push_back(&(*lcb_out));
            }
            return Status::OK;
        }

        // Still conflicted with someone else after rollback — re-add edges
        for (const auto &holder : conflicts)
            wfg_.add_edge(tid, holder);
    }

    // ── 4. No deadlock (or still conflicted after resolution) — suspend ──

    auto &suspend_queue = lock_table_[key];
    suspend_queue.push_back({tid, key, type, LockStatus::SUSPENDED, seq});
    lcb_out = std::prev(suspend_queue.end());
    if (type == LockType::EXCLUSIVE_ADD)
        all_add_locks_.push_back(&(*lcb_out));
    return Status::SUSPENDED;
}

// ── upgrade_lock ─────────────────────────────────────────────────────────────

Status LockManager::upgrade_lock(std::list<LCB>::iterator &lcb)
{
    // TODO: implement when needed
    // Remove the shared lock and request a new exclusive lock placed after
    // all current shared locks in the queue.
    (void)lcb;
    return Status::FAIL;
}

// ── release_lock ─────────────────────────────────────────────────────────────

Status LockManager::release_lock(std::list<LCB>::iterator &lcb)
{
    // Remove from add lock registries before erasing the LCB
    if (lcb->type == LockType::EXCLUSIVE_ADD)
    {
        if (lcb->status == LockStatus::ACTIVE)
        {
            auto it = std::find(active_add_locks_.begin(), active_add_locks_.end(), &(*lcb));
            if (it != active_add_locks_.end())
                active_add_locks_.erase(it);
        }
        auto it2 = std::find(all_add_locks_.begin(), all_add_locks_.end(), &(*lcb));
        if (it2 != all_add_locks_.end())
            all_add_locks_.erase(it2);
    }

    // Remove LCB from the queue
    const ResourceKey key = lcb->key;
    auto table_it = lock_table_.find(key);
    if (table_it != lock_table_.end())
    {
        table_it->second.erase(lcb);
        if (table_it->second.empty())
            lock_table_.erase(table_it);
    }

    return Status::OK;
}

// ── transaction_finished ─────────────────────────────────────────────────────

void LockManager::transaction_finished(const std::string &tid)
{
    wfg_.remove_edges_for(tid);
    txns_.erase(tid);
}
