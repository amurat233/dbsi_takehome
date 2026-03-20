#include "wait_for_graph.h"

// ── add_edge ─────────────────────────────────────────────────────────────────

void WaitForGraph::add_edge(const std::string& waiter, const std::string& holder) {
    // TODO: implement
    // adj_[waiter].insert(holder);
}

// ── remove_edges_for ─────────────────────────────────────────────────────────

void WaitForGraph::remove_edges_for(const std::string& txn_id) {
    // TODO: implement
    // Remove txn_id as a waiter (erase adj_[txn_id]).
    // Remove txn_id from all other nodes' adjacency sets (as a holder).
}

// ── detect_cycle ─────────────────────────────────────────────────────────────

bool WaitForGraph::detect_cycle(const std::string& start,
                                std::string& youngest_txn) const {
    // TODO: implement
    // DFS/BFS from `start` looking for a cycle.
    // If a cycle is found, identify the youngest transaction in the cycle
    // using is_younger_ comparator and set youngest_txn.
    return false;
}

// ── set_age_comparator ───────────────────────────────────────────────────────

void WaitForGraph::set_age_comparator(AgeFn fn) {
    is_younger_ = fn;
}
