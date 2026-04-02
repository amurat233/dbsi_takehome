// bench_main.cpp
// Standalone benchmark driver for the DBSI system.
//
// Runs the 6-step protocol from Question 3(a) against the files in bench_data/
// and prints a summary table.  Does NOT affect main.cpp or the existing tests.
//
// Build:  make dbsi_bench
// Run:    ./dbsi_bench          (from the source/ directory)

#include "common.h"
#include "database.h"
#include "lock_manager.h"
#include "transaction.h"
#include "command.h"
#include "parser.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

// ── Global state (mirrors main.cpp) ─────────────────────────────────────────

static Database   db;
static LockManager lm;
static std::unordered_map<std::string, std::unique_ptr<Transaction>> txns;

// ── Transaction lifecycle helpers ────────────────────────────────────────────

static Transaction& begin_txn(const std::string& tid) {
    txns.emplace(tid, std::make_unique<Transaction>(tid));
    return *txns.at(tid);
}

// Commit txn and return elapsed ms.
static long long commit_txn(const std::string& tid) {
    auto it = txns.find(tid);
    if (it == txns.end()) return 0;
    Transaction* t = it->second.get();
    t->start_command_timer();
    t->commit(lm);
    long long ms = t->get_command_elapsed_ms();
    txns.erase(it);
    return ms;
}

// Rollback txn and return elapsed ms.
static long long rollback_txn(const std::string& tid) {
    auto it = txns.find(tid);
    if (it == txns.end()) return 0;
    Transaction* t = it->second.get();
    t->start_command_timer();
    t->rollback(lm, db);
    long long ms = t->get_command_elapsed_ms();
    txns.erase(it);
    return ms;
}

// ── Command helpers ──────────────────────────────────────────────────────────
// These call the Command objects directly (no REPL overhead).
// print_result() is intentionally NOT called — we use getters for clean output.

// Returns {tuples_added, elapsed_ms}.
static std::pair<int, long long> run_add(Transaction& txn,
                                          const std::string& rel,
                                          const std::string& filepath) {
    if (!db.has_relation(rel))
        db.create_relation(rel);

    auto tuples = parse_csv_file(filepath);
    txn.start_command_timer();
    txn.set_status(TransactionStatus::ACTIVE);
    AddCommand cmd(txn, lm, db, rel, tuples);
    Status s = cmd.execute();
    txn.set_status(TransactionStatus::DONE);

    if (s == Status::SUSPENDED)
        std::cerr << "[bench] WARNING: ADD on " << rel << " suspended unexpectedly\n";

    return {cmd.get_tuples_added(), txn.get_command_elapsed_ms()};
}

// Returns {tuples_deleted, elapsed_ms}.
static std::pair<int, long long> run_delete(Transaction& txn,
                                             const std::string& rel,
                                             const std::string& filepath) {
    if (!db.has_relation(rel)) {
        std::cerr << "[bench] WARNING: relation " << rel << " does not exist\n";
        return {0, 0};
    }

    auto tuples = parse_csv_file(filepath);
    txn.start_command_timer();
    txn.set_status(TransactionStatus::ACTIVE);
    DeleteCommand cmd(txn, lm, db, rel, tuples);
    Status s = cmd.execute();
    txn.set_status(TransactionStatus::DONE);

    if (s == Status::SUSPENDED)
        std::cerr << "[bench] WARNING: DELETE on " << rel << " suspended unexpectedly\n";

    return {cmd.get_tuples_deleted(), txn.get_command_elapsed_ms()};
}

// Returns {answer_count, elapsed_ms}.
// QueryCommand::execute() streams rows to stdout, so we redirect cout to a
// null sink while it runs and restore it afterwards.
static std::pair<int, long long> run_query(Transaction& txn,
                                            const std::vector<QueryAtom>& atoms) {
    // Redirect stdout to /dev/null for the duration of query execution so
    // per-row output does not pollute the benchmark table.
    std::ofstream null_sink("/dev/null");
    std::streambuf* saved = std::cout.rdbuf(null_sink.rdbuf());

    txn.start_command_timer();
    txn.set_status(TransactionStatus::ACTIVE);
    QueryCommand cmd(txn, lm, db, atoms);
    Status s = cmd.execute();
    txn.set_status(TransactionStatus::DONE);
    long long ms = txn.get_command_elapsed_ms();

    std::cout.rdbuf(saved);  // restore stdout

    if (s == Status::SUSPENDED)
        std::cerr << "[bench] WARNING: QUERY suspended unexpectedly\n";

    return {cmd.get_answer_count(), ms};
}

// ── File discovery ───────────────────────────────────────────────────────────

// Return all regular files in dir, sorted by filename.
static std::vector<fs::path> sorted_files(const fs::path& dir) {
    std::vector<fs::path> files;
    for (const auto& e : fs::directory_iterator(dir))
        if (e.is_regular_file())
            files.push_back(e.path());
    std::sort(files.begin(), files.end());
    return files;
}

// "01-type" → "type"
static std::string rel_from_update_name(const std::string& stem) {
    auto pos = stem.find('-');
    return (pos != std::string::npos) ? stem.substr(pos + 1) : stem;
}

// ── Table printing ────────────────────────────────────────────────────────────

static constexpr int COL_STEP   = 8;
static constexpr int COL_ACTION = 32;
static constexpr int COL_TIME   = 10;
static constexpr int COL_ANS    = 12;

static void print_header() {
    std::cout << std::left
              << std::setw(COL_STEP)   << "Step"
              << std::setw(COL_ACTION) << "Action"
              << std::right
              << std::setw(COL_TIME)   << "Time (ms)"
              << std::setw(COL_ANS)    << "# Answers"
              << "\n"
              << std::string(COL_STEP + COL_ACTION + COL_TIME + COL_ANS, '-')
              << "\n";
}

static void print_row(const std::string& step,
                      const std::string& action,
                      long long ms,
                      int answers = -1) {
    std::cout << std::left
              << std::setw(COL_STEP)   << step
              << std::setw(COL_ACTION) << action
              << std::right
              << std::setw(COL_TIME)   << ms;
    if (answers >= 0)
        std::cout << std::setw(COL_ANS) << answers;
    else
        std::cout << std::setw(COL_ANS) << "";
    std::cout << "\n";
}

static void print_divider() {
    std::cout << std::string(COL_STEP + COL_ACTION + COL_TIME + COL_ANS, '-') << "\n";
}

// ── Benchmark steps ──────────────────────────────────────────────────────────

// Step 1: import all data → rollback.
static void step1(const std::vector<fs::path>& data_files) {
    Transaction& txn = begin_txn("T_s1");
    long long import_ms = 0;
    for (const auto& f : data_files) {
        auto [added, ms] = run_add(txn, f.stem().string(), f.string());
        import_ms += ms;
    }
    long long rollback_ms = rollback_txn("T_s1");

    print_row("Step 1", "Import:", import_ms);
    print_row("",       "Rollback:", rollback_ms);
    print_divider();
}

// Step 2: import all data → commit.
static void step2(const std::vector<fs::path>& data_files) {
    Transaction& txn = begin_txn("T_s2");
    long long import_ms = 0;
    for (const auto& f : data_files) {
        auto [added, ms] = run_add(txn, f.stem().string(), f.string());
        import_ms += ms;
    }
    long long commit_ms = commit_txn("T_s2");

    print_row("Step 2", "Import:", import_ms);
    print_row("",       "Commit:", commit_ms);
    print_divider();
}

// Step 3: evaluate all queries → commit.
static void step3(const std::vector<fs::path>& query_files) {
    Transaction& txn = begin_txn("T_s3");

    int q = 1;
    for (const auto& f : query_files) {
        std::ifstream ifs(f);
        std::string text((std::istreambuf_iterator<char>(ifs)), {});
        // Trim trailing whitespace/newlines.
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' '))
            text.pop_back();

        auto atoms = parse_query(text);
        auto [answers, ms] = run_query(txn, atoms);
        print_row("Step 3", "Query " + std::to_string(q++) + ":", ms, answers);
    }

    long long commit_ms = commit_txn("T_s3");
    print_row("", "Commit:", commit_ms);
    print_divider();
}

// Step 4: delete each update file in its own open transaction → rollback all.
static void step4(const std::vector<fs::path>& update_files) {
    std::vector<std::string> open_tids;
    long long total_delete_ms = 0;

    for (size_t i = 0; i < update_files.size(); ++i) {
        const auto& f  = update_files[i];
        std::string rel = rel_from_update_name(f.stem().string());
        std::string tid = "T_s4_" + std::to_string(i + 1);
        Transaction& txn = begin_txn(tid);
        open_tids.push_back(tid);

        auto [deleted, ms] = run_delete(txn, rel, f.string());
        total_delete_ms += ms;
    }

    long long total_rollback_ms = 0;
    for (const auto& tid : open_tids)
        total_rollback_ms += rollback_txn(tid);

    print_row("Step 4", "Deletion:", total_delete_ms);
    print_row("",       "Rollback:", total_rollback_ms);
    print_divider();
}

// Step 5: delete all update files in a single transaction → commit.
static void step5(const std::vector<fs::path>& update_files) {
    Transaction& txn = begin_txn("T_s5");
    long long total_delete_ms = 0;

    for (const auto& f : update_files) {
        std::string rel = rel_from_update_name(f.stem().string());
        auto [deleted, ms] = run_delete(txn, rel, f.string());
        total_delete_ms += ms;
    }

    long long commit_ms = commit_txn("T_s5");

    print_row("Step 5", "Deletion:", total_delete_ms);
    print_row("",       "Commit:", commit_ms);
    print_divider();
}

// Step 6: evaluate all queries (post-deletion) → commit.
static void step6(const std::vector<fs::path>& query_files) {
    Transaction& txn = begin_txn("T_s6");

    int q = 1;
    for (const auto& f : query_files) {
        std::ifstream ifs(f);
        std::string text((std::istreambuf_iterator<char>(ifs)), {});
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' '))
            text.pop_back();

        auto atoms = parse_query(text);
        auto [answers, ms] = run_query(txn, atoms);
        print_row("Step 6", "Query " + std::to_string(q++) + ":", ms, answers);
    }

    long long commit_ms = commit_txn("T_s6");
    print_row("", "Commit:", commit_ms);
    print_divider();
}

// ── Entry point ──────────────────────────────────────────────────────────────

int main() {
    lm.set_database(&db);

    const fs::path bench      = "bench_data";
    const fs::path data_dir   = bench / "data";
    const fs::path queries_dir = bench / "queries";
    const fs::path updates_dir = bench / "updates";

    if (!fs::exists(data_dir) || !fs::exists(queries_dir) || !fs::exists(updates_dir)) {
        std::cerr << "ERROR: bench_data/ directory not found. "
                     "Run from the source/ directory.\n";
        return 1;
    }

    auto data_files   = sorted_files(data_dir);
    auto query_files  = sorted_files(queries_dir);
    auto update_files = sorted_files(updates_dir);

    std::cout << "DBSI Benchmark  (" << data_files.size()   << " relations, "
                                     << query_files.size()  << " queries, "
                                     << update_files.size() << " update files)\n\n";
    print_header();

    step1(data_files);
    step2(data_files);
    step3(query_files);
    step4(update_files);
    step5(update_files);
    step6(query_files);

    return 0;
}
