#ifndef WAIT_FOR_GRAPH_H
#define WAIT_FOR_GRAPH_H

#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>

// ── Wait-For Graph ───────────────────────────────────────────────────────────
// Directed graph: edge (A → B) means transaction A is waiting for B to release
// a lock.  Used for deadlock detection.

class WaitForGraph {
public:
    WaitForGraph() = default;

    // Add an edge: `waiter` is waiting on `holder`.
    void add_edge(const std::string& waiter, const std::string& holder);

    // Remove all edges involving `txn_id` (both as waiter and as holder).
    void remove_edges_for(const std::string& txn_id);

    // Detect whether a cycle exists.  If so, returns true and sets
    // `youngest_txn` to the transaction ID that should be rolled back.
    // The caller must supply a way to compare transaction ages (via the
    // transaction map).
    // `start` is the txn that just became a waiter (optimisation: only need
    // to check cycles reachable from `start`).
    bool detect_cycle(const std::string& start,
                      std::string& youngest_txn) const;

    // Provide a callback so the graph can determine which txn is youngest.
    // This is set once by the transaction manager at startup / when needed.
    using AgeFn = std::function<bool(const std::string& a, const std::string& b)>;
    void set_age_comparator(AgeFn fn);

private:
    // adjacency list: node → set of nodes it waits on
    std::unordered_map<std::string, std::unordered_set<std::string>> adj_;

    AgeFn is_younger_; // returns true if a is younger than b
};

#endif // WAIT_FOR_GRAPH_H
