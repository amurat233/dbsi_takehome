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
#include <iostream>
#include <memory>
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

// ── Output helpers ────────────────────────────────────────────────────────────

static void print_timing(const std::string& label, long long ms) {
    std::cout << "  " << label << " " << ms << " ms\n";
}

static void print_query_timing(int q, long long ms, int answers) {
    std::cout << "  Q" << q << ": " << ms << " ms, " << answers << " answers\n";
}

// ── Benchmark steps ──────────────────────────────────────────────────────────

static std::string read_file(const fs::path& f) {
    std::ifstream ifs(f);
    std::string text((std::istreambuf_iterator<char>(ifs)), {});
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' '))
        text.pop_back();
    return text;
}

// ── Benchmark steps ──────────────────────────────────────────────────────────

static void step1(const std::vector<fs::path>& data_files) {
    std::cout << "Step 1: import + rollback\n";
    Transaction& txn = begin_txn("T_s1");
    long long import_ms = 0;
    for (const auto& f : data_files) {
        auto [added, ms] = run_add(txn, f.stem().string(), f.string());
        import_ms += ms;
    }
    long long rollback_ms = rollback_txn("T_s1");
    print_timing("import:", import_ms);
    print_timing("rollback:", rollback_ms);
}

static void step2(const std::vector<fs::path>& data_files) {
    std::cout << "Step 2: import + commit\n";
    Transaction& txn = begin_txn("T_s2");
    long long import_ms = 0;
    for (const auto& f : data_files) {
        auto [added, ms] = run_add(txn, f.stem().string(), f.string());
        import_ms += ms;
    }
    long long commit_ms = commit_txn("T_s2");
    print_timing("import:", import_ms);
    print_timing("commit:", commit_ms);
}

static void step3(const std::vector<fs::path>& query_files) {
    std::cout << "Step 3: queries + commit\n";
    Transaction& txn = begin_txn("T_s3");
    int q = 1;
    for (const auto& f : query_files) {
        auto atoms = parse_query(read_file(f));
        auto [answers, ms] = run_query(txn, atoms);
        print_query_timing(q++, ms, answers);
    }
    print_timing("commit:", commit_txn("T_s3"));
}

static void step4(const std::vector<fs::path>& update_files) {
    std::cout << "Step 4: delete each update (separate txns) + rollback all\n";
    std::vector<std::string> open_tids;
    long long total_delete_ms = 0;
    for (size_t i = 0; i < update_files.size(); ++i) {
        std::string rel = rel_from_update_name(update_files[i].stem().string());
        std::string tid = "T_s4_" + std::to_string(i + 1);
        Transaction& txn = begin_txn(tid);
        open_tids.push_back(tid);
        auto [deleted, ms] = run_delete(txn, rel, update_files[i].string());
        total_delete_ms += ms;
    }
    long long total_rollback_ms = 0;
    for (const auto& tid : open_tids)
        total_rollback_ms += rollback_txn(tid);
    print_timing("deletion:", total_delete_ms);
    print_timing("rollback:", total_rollback_ms);
}

static void step5(const std::vector<fs::path>& update_files) {
    std::cout << "Step 5: delete all updates (single txn) + commit\n";
    Transaction& txn = begin_txn("T_s5");
    long long total_delete_ms = 0;
    for (const auto& f : update_files) {
        auto [deleted, ms] = run_delete(txn, rel_from_update_name(f.stem().string()), f.string());
        total_delete_ms += ms;
    }
    print_timing("deletion:", total_delete_ms);
    print_timing("commit:", commit_txn("T_s5"));
}

static void step6(const std::vector<fs::path>& query_files) {
    std::cout << "Step 6: queries (post-deletion) + commit\n";
    Transaction& txn = begin_txn("T_s6");
    int q = 1;
    for (const auto& f : query_files) {
        auto atoms = parse_query(read_file(f));
        auto [answers, ms] = run_query(txn, atoms);
        print_query_timing(q++, ms, answers);
    }
    print_timing("commit:", commit_txn("T_s6"));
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

    step1(data_files);
    step2(data_files);
    step3(query_files);
    step4(update_files);
    step5(update_files);
    step6(query_files);

    return 0;
}
