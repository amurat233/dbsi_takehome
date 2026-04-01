// Unit tests for LockManager: tests only how lock requests interact.
// Transaction objects are used only as lightweight handles (for txn ID and
// start time), not for their commit/rollback logic.

#include "lock_manager.h"
#include "transaction.h"
#include "database.h"
#include "command.h"

#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) \
    do { std::cout << "TEST " << (name) << "... "; } while(0)

#define PASS() \
    do { std::cout << "PASS" << std::endl; tests_passed++; } while(0)

#define ASSERT(cond) \
    do { if (!(cond)) { \
        std::cout << "FAIL (line " << __LINE__ << ": " #cond ")" << std::endl; \
        tests_failed++; return; \
    } } while(0)

// Small sleep so transactions get distinct start_time_ values.
static void tick() {
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
}

// Fresh LockManager + Database for each test.
struct Env {
    Database db;
    LockManager lm;
    Env() { lm.set_database(&db); }
};

// ─── Shorthand ───────────────────────────────────────────────────────────
using LT = LockType;
using LS = LockStatus;
using It = std::list<LCB>::iterator;

// ═══════════════════════════════════════════════════════════════════════════
// 1. No contention → grant immediately
// ═══════════════════════════════════════════════════════════════════════════

static void test_basic_grant() {
    TEST("basic_grant");
    Env e;
    Transaction t("T1");
    It lcb;

    ASSERT(e.lm.request_lock(t, LT::SHARED, {"R",1,2}, lcb) == Status::OK);
    ASSERT(lcb->status == LS::ACTIVE);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 2. SHARED + SHARED → both granted
// ═══════════════════════════════════════════════════════════════════════════

static void test_shared_shared() {
    TEST("shared_shared_compatible");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2");
    It a, b;

    ASSERT(e.lm.request_lock(t1, LT::SHARED, {"R",1,2}, a) == Status::OK);
    ASSERT(e.lm.request_lock(t2, LT::SHARED, {"R",1,2}, b) == Status::OK);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 3. SHARED + EXCL_ADD on same key → EXCL_ADD suspended
// ═══════════════════════════════════════════════════════════════════════════

static void test_shared_blocks_excl_add() {
    TEST("shared_blocks_excl_add");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2");
    It a, b;

    ASSERT(e.lm.request_lock(t1, LT::SHARED,        {"R",1,2}, a) == Status::OK);
    ASSERT(e.lm.request_lock(t2, LT::EXCLUSIVE_ADD,  {"R",1,2}, b) == Status::SUSPENDED);
    ASSERT(b->status == LS::SUSPENDED);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 4. EXCL_ADD + SHARED on same key → SHARED suspended
// ═══════════════════════════════════════════════════════════════════════════

static void test_excl_add_blocks_shared() {
    TEST("excl_add_blocks_shared");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2");
    It a, b;

    ASSERT(e.lm.request_lock(t1, LT::EXCLUSIVE_ADD, {"R",1,2}, a) == Status::OK);
    ASSERT(e.lm.request_lock(t2, LT::SHARED,        {"R",1,2}, b) == Status::SUSPENDED);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 5. EXCL_ADD + EXCL_ADD on same key → second suspended
// ═══════════════════════════════════════════════════════════════════════════

static void test_excl_add_blocks_excl_add() {
    TEST("excl_add_blocks_excl_add");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2");
    It a, b;

    ASSERT(e.lm.request_lock(t1, LT::EXCLUSIVE_ADD, {"R",1,2}, a) == Status::OK);
    ASSERT(e.lm.request_lock(t2, LT::EXCLUSIVE_ADD, {"R",1,2}, b) == Status::SUSPENDED);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 6. EXCL_DELETE + PREDICATE on same key → compatible (granted)
// ═══════════════════════════════════════════════════════════════════════════

static void test_excl_delete_compat_predicate() {
    TEST("excl_delete_compat_predicate");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2");
    It a, b;

    ASSERT(e.lm.request_lock(t1, LT::EXCLUSIVE_DELETE, {"R",3,4}, a) == Status::OK);
    ASSERT(e.lm.request_lock(t2, LT::PREDICATE,        {"R",3,4}, b) == Status::OK);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 7. PREDICATE + PREDICATE → compatible
// ═══════════════════════════════════════════════════════════════════════════

static void test_predicate_predicate() {
    TEST("predicate_predicate_compatible");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2");
    It a, b;

    ResourceKey pk{"R", INT_MIN, INT_MIN};
    ASSERT(e.lm.request_lock(t1, LT::PREDICATE, pk, a) == Status::OK);
    ASSERT(e.lm.request_lock(t2, LT::PREDICATE, pk, b) == Status::OK);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 8. PREDICATE + SHARED → compatible
// ═══════════════════════════════════════════════════════════════════════════

static void test_predicate_compat_shared() {
    TEST("predicate_compat_shared");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2");
    It a, b;

    ASSERT(e.lm.request_lock(t1, LT::PREDICATE, {"R",1,INT_MIN}, a) == Status::OK);
    ASSERT(e.lm.request_lock(t2, LT::SHARED,    {"R",1,INT_MIN}, b) == Status::OK);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 9. Duplicate request for already-active lock → DONE
// ═══════════════════════════════════════════════════════════════════════════

static void test_duplicate_done() {
    TEST("duplicate_returns_done");
    Env e;
    Transaction t("T1");
    It a, b;

    ASSERT(e.lm.request_lock(t, LT::SHARED, {"R",1,2}, a) == Status::OK);
    ASSERT(e.lm.request_lock(t, LT::SHARED, {"R",1,2}, b) == Status::DONE);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 10. Release → re-request of suspended lock succeeds
// ═══════════════════════════════════════════════════════════════════════════

static void test_release_then_rerequest() {
    TEST("release_then_rerequest");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2");
    It a, b;

    ASSERT(e.lm.request_lock(t1, LT::EXCLUSIVE_ADD, {"R",1,2}, a) == Status::OK);
    ASSERT(e.lm.request_lock(t2, LT::SHARED,        {"R",1,2}, b) == Status::SUSPENDED);

    e.lm.release_lock(a);
    ASSERT(e.lm.request_lock(t2, LT::SHARED, {"R",1,2}, b) == Status::OK);
    ASSERT(b->status == LS::ACTIVE);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 11. Cross-key: EXCL_ADD on R(a,b) conflicts with PREDICATE on R(a,*)
// ═══════════════════════════════════════════════════════════════════════════

static void test_add_conflicts_pred_col1() {
    TEST("add_conflicts_predicate_R(a,*)");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2");
    It a, b;

    ASSERT(e.lm.request_lock(t1, LT::PREDICATE,     {"R",3,INT_MIN}, a) == Status::OK);
    ASSERT(e.lm.request_lock(t2, LT::EXCLUSIVE_ADD,  {"R",3,7},      b) == Status::SUSPENDED);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 12. Cross-key: EXCL_ADD on R(a,b) conflicts with PREDICATE on R(*,b)
// ═══════════════════════════════════════════════════════════════════════════

static void test_add_conflicts_pred_col2() {
    TEST("add_conflicts_predicate_R(*,b)");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2");
    It a, b;

    ASSERT(e.lm.request_lock(t1, LT::PREDICATE,     {"R",INT_MIN,7}, a) == Status::OK);
    ASSERT(e.lm.request_lock(t2, LT::EXCLUSIVE_ADD,  {"R",3,7},      b) == Status::SUSPENDED);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 13. Cross-key: EXCL_ADD on R(a,b) conflicts with PREDICATE on R(*,*)
// ═══════════════════════════════════════════════════════════════════════════

static void test_add_conflicts_pred_wildcard() {
    TEST("add_conflicts_predicate_R(*,*)");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2");
    It a, b;

    ASSERT(e.lm.request_lock(t1, LT::PREDICATE,     {"R",INT_MIN,INT_MIN}, a) == Status::OK);
    ASSERT(e.lm.request_lock(t2, LT::EXCLUSIVE_ADD,  {"R",99,100},         b) == Status::SUSPENDED);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 14. Cross-key: EXCL_ADD does NOT conflict with unrelated predicate
// ═══════════════════════════════════════════════════════════════════════════

static void test_add_no_conflict_unrelated_pred() {
    TEST("add_no_conflict_unrelated_predicate");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2");
    It a, b;

    // Predicate R(1,*) — only covers col1=1
    ASSERT(e.lm.request_lock(t1, LT::PREDICATE,    {"R",1,INT_MIN}, a) == Status::OK);
    // Add R(2,5) — col1=2, no overlap
    ASSERT(e.lm.request_lock(t2, LT::EXCLUSIVE_ADD, {"R",2,5},      b) == Status::OK);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 15. Cross-key: PREDICATE conflicts with active EXCL_ADD
// ═══════════════════════════════════════════════════════════════════════════

static void test_pred_conflicts_active_add() {
    TEST("predicate_conflicts_active_add");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2");
    It a, b;

    ASSERT(e.lm.request_lock(t1, LT::EXCLUSIVE_ADD, {"R",3,4},       a) == Status::OK);
    ASSERT(e.lm.request_lock(t2, LT::PREDICATE,     {"R",INT_MIN,4}, b) == Status::SUSPENDED);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 16. EXCL_DELETE does NOT trigger cross-key predicate conflict
//     (deletes can't create phantom rows)
// ═══════════════════════════════════════════════════════════════════════════

static void test_delete_no_cross_key_pred_conflict() {
    TEST("delete_no_cross_key_predicate_conflict");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2");
    It a, b;

    ASSERT(e.lm.request_lock(t1, LT::PREDICATE,        {"R",INT_MIN,4}, a) == Status::OK);
    ASSERT(e.lm.request_lock(t2, LT::EXCLUSIVE_DELETE,  {"R",3,4},      b) == Status::OK);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 17. Queue fairness: suspended EXCL blocks later SHARED on same key
// ═══════════════════════════════════════════════════════════════════════════

static void test_queue_fairness() {
    TEST("queue_fairness");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2"); tick();
    Transaction t3("T3");
    It a, b, c;

    ASSERT(e.lm.request_lock(t1, LT::SHARED,        {"R",1,2}, a) == Status::OK);
    ASSERT(e.lm.request_lock(t2, LT::EXCLUSIVE_ADD,  {"R",1,2}, b) == Status::SUSPENDED);
    // T3 SHARED should not jump ahead of T2's suspended EXCL
    ASSERT(e.lm.request_lock(t3, LT::SHARED,         {"R",1,2}, c) == Status::SUSPENDED);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 18. Deadlock: youngest txn rolled back, older txn gets lock
//     (Appendix A: T7 adds, T8's predicate causes deadlock, T8 rolled back)
// ═══════════════════════════════════════════════════════════════════════════

static void test_deadlock_youngest_victim() {
    TEST("deadlock_youngest_victim");
    Env e;
    e.db.create_relation("S");

    // T7 older, T8 younger
    Transaction t7("T7"); tick();
    Transaction t8("T8");
    It lcb;

    // Both hold predicate S(6,*)
    ResourceKey pk{"S", 6, INT_MIN};
    ASSERT(e.lm.request_lock(t7, LT::PREDICATE, pk, lcb) == Status::OK);
    t7.add_lock(lcb);
    ASSERT(e.lm.request_lock(t8, LT::PREDICATE, pk, lcb) == Status::OK);
    t8.add_lock(lcb);

    // T8 adds S(6,16) — conflicts with T7's predicate → suspended
    ResourceKey ak{"S", 6, 16};
    ASSERT(e.lm.request_lock(t8, LT::EXCLUSIVE_ADD, ak, lcb) == Status::SUSPENDED);
    t8.add_lock(lcb);

    // T7 adds S(6,16) — deadlock! T8 younger → rolled back, T7 gets lock
    e.lm.clear_rolled_back_txns();
    ASSERT(e.lm.request_lock(t7, LT::EXCLUSIVE_ADD, ak, lcb) == Status::OK);

    auto& rb = e.lm.get_rolled_back_txns();
    ASSERT(rb.size() == 1 && rb[0] == "T8");
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 19. Deadlock: requester is youngest → requester gets FAIL
// ═══════════════════════════════════════════════════════════════════════════

static void test_deadlock_requester_victim() {
    TEST("deadlock_requester_is_victim");
    Env e;
    e.db.create_relation("R");

    // Told older, Tyoung younger
    Transaction told("Told"); tick();
    Transaction tyoung("Tyoung");
    It lcb;

    ResourceKey pk{"R", INT_MIN, INT_MIN};
    ASSERT(e.lm.request_lock(told,   LT::PREDICATE, pk, lcb) == Status::OK);
    told.add_lock(lcb);
    ASSERT(e.lm.request_lock(tyoung, LT::PREDICATE, pk, lcb) == Status::OK);
    tyoung.add_lock(lcb);

    // Told adds R(1,1) — conflicts with Tyoung's predicate → suspended
    ResourceKey ak{"R", 1, 1};
    ASSERT(e.lm.request_lock(told, LT::EXCLUSIVE_ADD, ak, lcb) == Status::SUSPENDED);
    told.add_lock(lcb);

    // Tyoung adds R(1,1) — deadlock! Tyoung is younger → Tyoung gets FAIL
    ASSERT(e.lm.request_lock(tyoung, LT::EXCLUSIVE_ADD, ak, lcb) == Status::FAIL);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 20. Suspension scenario from Appendix A: T1 holds EXCL_ADD on R(3,4),
//     T2 tries EXCL_DELETE on same tuple → suspended.
//     Release T1's lock → T2 re-request succeeds.
// ═══════════════════════════════════════════════════════════════════════════

static void test_delete_suspended_by_add() {
    TEST("delete_suspended_by_add_then_released");
    Env e;
    Transaction t1("T1"); tick();
    Transaction t2("T2");
    It a, b;

    ASSERT(e.lm.request_lock(t1, LT::EXCLUSIVE_ADD,    {"R",3,4}, a) == Status::OK);
    ASSERT(e.lm.request_lock(t2, LT::EXCLUSIVE_DELETE,  {"R",3,4}, b) == Status::SUSPENDED);

    e.lm.release_lock(a);
    e.lm.transaction_finished("T1");

    ASSERT(e.lm.request_lock(t2, LT::EXCLUSIVE_DELETE, {"R",3,4}, b) == Status::OK);
    ASSERT(b->status == LS::ACTIVE);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════
// 21. Predicate rollback unblocks add (from Appendix A: T4 rolls back,
//     T5's suspended add on S proceeds)
// ═══════════════════════════════════════════════════════════════════════════

static void test_predicate_release_unblocks_add() {
    TEST("predicate_release_unblocks_add");
    Env e;
    Transaction t4("T4"); tick();
    Transaction t5("T5");
    It lcb;

    // T4 holds predicate S(6,*)
    ASSERT(e.lm.request_lock(t4, LT::PREDICATE,     {"S",6,INT_MIN}, lcb) == Status::OK);
    It pred_lcb = lcb;

    // T5 tries to add S(6,15) — conflicts cross-key → suspended
    ASSERT(e.lm.request_lock(t5, LT::EXCLUSIVE_ADD, {"S",6,15},      lcb) == Status::SUSPENDED);

    // Release T4's predicate
    e.lm.release_lock(pred_lcb);
    e.lm.transaction_finished("T4");

    // T5 re-requests → should now succeed
    ASSERT(e.lm.request_lock(t5, LT::EXCLUSIVE_ADD, {"S",6,15}, lcb) == Status::OK);
    PASS();
}

// ═══════════════════════════════════════════════════════════════════════════

int main() {
    test_basic_grant();
    test_shared_shared();
    test_shared_blocks_excl_add();
    test_excl_add_blocks_shared();
    test_excl_add_blocks_excl_add();
    test_excl_delete_compat_predicate();
    test_predicate_predicate();
    test_predicate_compat_shared();
    test_duplicate_done();
    test_release_then_rerequest();
    test_add_conflicts_pred_col1();
    test_add_conflicts_pred_col2();
    test_add_conflicts_pred_wildcard();
    test_add_no_conflict_unrelated_pred();
    test_pred_conflicts_active_add();
    test_delete_no_cross_key_pred_conflict();
    test_queue_fairness();
    test_deadlock_youngest_victim();
    test_deadlock_requester_victim();
    test_delete_suspended_by_add();
    test_predicate_release_unblocks_add();

    std::cout << "\n" << tests_passed << "/" << (tests_passed + tests_failed)
              << " passed, " << tests_failed << " failed" << std::endl;
    return tests_failed > 0 ? 1 : 0;
}
