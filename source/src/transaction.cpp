#include "transaction.h"
#include "lock_manager.h"
#include "database.h"
#include "command.h"

// ── Constructor ──────────────────────────────────────────────────────────────

Transaction::Transaction(const std::string& tid)
    : tid_(tid),
      status_(TransactionStatus::DONE),
      start_time_(std::chrono::steady_clock::now()) {}

// ── Command timing ───────────────────────────────────────────────────────────

void Transaction::start_command_timer() {
    command_start_time_ = std::chrono::steady_clock::now();
}

long long Transaction::get_command_elapsed_ms() const {
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        now - command_start_time_).count();
}

// ── Lock tracking ────────────────────────────────────────────────────────────

void Transaction::add_lock(std::list<LCB>::iterator lcb) {
    for (const auto& existing : locks_) {
        if (existing == lcb) return;  // already tracked
    }
    locks_.push_back(lcb);
}

void Transaction::log_action(ActionType type, const std::string& rel, int a, int b) {
    actions_.push_back({type, rel, a, b});
}

// ── Commit ───────────────────────────────────────────────────────────────────

void Transaction::commit(LockManager& lm) {
    for (auto& lcb : locks_) {
        lm.release_lock(lcb);
    }
    locks_.clear();
    actions_.clear();
    lm.transaction_finished(tid_);
}

// ── Rollback ─────────────────────────────────────────────────────────────────

void Transaction::rollback(LockManager& lm, Database& db) {
    for (auto it = actions_.rbegin(); it != actions_.rend(); ++it) {
        Relation* rel = db.get_relation(it->relation);
        if (!rel) continue;
        if (it->type == ActionType::ADD) {
            rel->remove(it->col1, it->col2);
        } else {
            rel->insert(it->col1, it->col2);
        }
    }
    for (auto& lcb : locks_) {
        lm.release_lock(lcb);
    }
    locks_.clear();
    actions_.clear();
    lm.transaction_finished(tid_);
}

// ── Pending command management ───────────────────────────────────────────────

void Transaction::set_pending_command(std::unique_ptr<Command> cmd) {
    pending_command_ = std::move(cmd);
}

std::unique_ptr<Command> Transaction::release_pending_command() {
    return std::move(pending_command_);
}
