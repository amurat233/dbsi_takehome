#include "lock_manager.h"
#include "transaction.h"
#include "database.h"

#include <iostream>

// Constructor / Destructor

LockManager::LockManager()
{
    wfg_.set_age_comparator([this](const std::string &a, const std::string &b) -> bool
                            {
        auto a_it = txns_.find(a);
        auto b_it = txns_.find(b);
        if (a_it == txns_.end() || b_it == txns_.end()) return false;
        return a_it->second->get_start_time() > b_it->second->get_start_time(); });
}

LockManager::~LockManager()
{
    for (auto &[key, list] : lock_table_)
    {
        while (!list.empty())
        {
            LCB *node = list.head;
            list.remove(node);
            delete node;
        }
    }
}

// Compatibility matrix
//
//  Held    \ Req    | SHARED | EXCL_ADD | EXCL_DEL | PREDICATE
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

// Conflict detection

void LockManager::find_same_key_conflicts(const std::string &txn_id,
                                          LockType type,
                                          const ResourceKey &key,
                                          std::unordered_set<std::string> &out)
{
    auto it = lock_table_.find(key);
    if (it == lock_table_.end() || it->second.empty())
        return;

    const LCB &first = it->second.front();
    if (first.txn_id != txn_id && !compatible(first.type, type))
    {
        for (const auto &lcb : it->second)
        {
            if (lcb.txn_id != txn_id)
                out.insert(lcb.txn_id);
        }
    }
}

void LockManager::find_cross_key_conflicts(const std::string &txn_id,
                                           LockType type,
                                           const ResourceKey &key,
                                           std::unordered_set<std::string> &out)
{
    if (type == LockType::EXCLUSIVE_ADD)
    {
        ResourceKey pred_keys[3] = {
            {key.rel, key.col1, INT_MIN},
            {key.rel, INT_MIN, key.col2},
            {key.rel, INT_MIN, INT_MIN}};

        for (const auto &pk : pred_keys)
        {
            auto it = lock_table_.find(pk);
            if (it == lock_table_.end())
                continue;

            for (const auto &lcb : it->second)
            {
                if (lcb.txn_id != txn_id && lcb.type == LockType::PREDICATE)
                    out.insert(lcb.txn_id);
            }
        }
    }
    else if (type == LockType::PREDICATE)
    {
        for (const auto *lcb : add_locks_)
        {
            if (lcb->txn_id == txn_id)
                continue;
            if (lcb->key.rel != key.rel)
                continue;

            bool col1_match = (key.col1 == INT_MIN || key.col1 == lcb->key.col1);
            bool col2_match = (key.col2 == INT_MIN || key.col2 == lcb->key.col2);
            if (col1_match && col2_match)
                out.insert(lcb->txn_id);
        }
    }
}

std::unordered_set<std::string> LockManager::find_conflicts(const std::string &txn_id,
                                                            LockType type,
                                                            const ResourceKey &key)
{
    std::unordered_set<std::string> conflicts;
    find_same_key_conflicts(txn_id, type, key, conflicts);
    find_cross_key_conflicts(txn_id, type, key, conflicts);
    return conflicts;
}

// ── request_lock ─────────────────────────────────────────────────────────────

Status LockManager::request_lock(Transaction &txn,
                                 LockType type,
                                 const ResourceKey &key,
                                 LCB *&lcb_out)
{
    const std::string &tid = txn.get_tid();
    txns_[tid] = &txn;

    // ── 1. Check if this txn already holds the same lock on this key ─────

    auto table_it = lock_table_.find(key);
    if (table_it != lock_table_.end())
    {
        for (auto &lcb : table_it->second)
        {
            if (lcb.txn_id == tid && lcb.type == type)
            {
                lcb_out = &lcb;
                return Status::DONE;
            }
        }
    }

    // ── 2. Check for conflicts ───────────────────────────────────────────

    auto conflicts = find_conflicts(tid, type, key);

    if (conflicts.empty())
    {
        auto *node = new LCB{tid, key, type};
        auto &list = lock_table_[key];
        list.push_back(node);
        lcb_out = node;
        if (type == LockType::EXCLUSIVE_ADD)
            add_locks_.insert(node);
        return Status::OK;
    }

    // ── 3. Conflict: add WFG edges and check for deadlock ────────────────

    for (const auto &holder : conflicts)
        wfg_.add_edge(tid, holder);

    std::string youngest;
    if (wfg_.detect_cycle(tid, youngest))
    {
        std::cout << "A deadlock was detected, and transaction "
                  << youngest << " was rolled back." << std::endl;

        if (youngest == tid)
        {
            wfg_.remove_edges_for(tid);
            return Status::FAIL;
        }

        auto victim_it = txns_.find(youngest);
        if (victim_it != txns_.end())
        {
            Transaction *victim = victim_it->second;
            victim->rollback(*this, *db_);
            rolled_back_txns_.push_back(youngest);
        }

        wfg_.remove_edges_for(tid);
        conflicts = find_conflicts(tid, type, key);

        if (conflicts.empty())
        {
            auto *node = new LCB{tid, key, type};
            auto &list = lock_table_[key];
            list.push_back(node);
            lcb_out = node;
            if (type == LockType::EXCLUSIVE_ADD)
                add_locks_.insert(node);
            return Status::OK;
        }

        for (const auto &holder : conflicts)
            wfg_.add_edge(tid, holder);
    }

    // ── 4. No deadlock (or still conflicted after resolution) — suspend ──

    return Status::SUSPENDED;
}

// ── release_lock ─────────────────────────────────────────────────────────────

void LockManager::release_lock(LCB *lcb)
{
    if (lcb->type == LockType::EXCLUSIVE_ADD)
        add_locks_.erase(lcb);

    if (lcb->parent)
        lcb->parent->remove(lcb);

    delete lcb;
}

// ── transaction_finished ─────────────────────────────────────────────────────

void LockManager::transaction_finished(const std::string &tid)
{
    wfg_.remove_edges_for(tid);
    txns_.erase(tid);
}
