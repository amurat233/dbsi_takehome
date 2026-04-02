#ifndef TRANSACTION_H
#define TRANSACTION_H

#include "common.h"

#include <chrono>
#include <list>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

// Forward declarations
class LockManager;
class Database;
class Command;
struct LCB;

// ── Action (rollback log entry) ──────────────────────────────────────────────

struct Action {
    ActionType  type;
    std::string relation;
    int col1;
    int col2;
};

// ── Transaction ──────────────────────────────────────────────────────────────

class Transaction {
public:
    explicit Transaction(const std::string& tid);

    const std::string& get_tid() const { return tid_; }
    TransactionStatus get_status() const { return status_; }
    void set_status(TransactionStatus s) { status_ = s; }

    // Transaction creation time (for youngest-txn deadlock resolution).
    std::chrono::steady_clock::time_point get_start_time() const { return start_time_; }

    // Command timing.
    void start_command_timer();
    long long get_command_elapsed_ms() const;

    // ── Lock tracking ────────────────────────────────────────────────────

    // Store an iterator to a granted LCB so we can release it later.
    void add_lock(std::list<LCB>::iterator lcb);
    const std::list<std::list<LCB>::iterator>& get_locks() const { return locks_; }

    // ── Rollback log ─────────────────────────────────────────────────────

    void log_action(ActionType type, const std::string& rel, int a, int b);
    const std::vector<Action>& get_actions() const { return actions_; }

    // ── Commit / Rollback ────────────────────────────────────────────────

    void commit(LockManager& lm);
    void rollback(LockManager& lm, Database& db);

    // ── Suspended command management ─────────────────────────────────────

    void set_pending_command(std::unique_ptr<Command> cmd);
    Command* get_pending_command() const { return pending_command_.get(); }
    std::unique_ptr<Command> release_pending_command();

private:
    std::string tid_;
    TransactionStatus status_ = TransactionStatus::DONE;
    std::chrono::steady_clock::time_point start_time_;
    std::chrono::steady_clock::time_point command_start_time_;

    std::vector<Action> actions_;                       // rollback log
    std::list<std::list<LCB>::iterator> locks_;         // held lock iterators
    std::unordered_set<LCB*> lock_set_;                 // for O(1) duplicate detection
    std::unique_ptr<Command> pending_command_;           // suspended command
};

#endif // TRANSACTION_H
