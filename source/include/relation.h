#ifndef RELATION_H
#define RELATION_H

#include "common.h"

#include <list>
#include <string>
#include <unordered_map>
#include <vector>

// ── Relation ─────────────────────────────────────────────────────────────────
// Stores a set of (int, int) tuples with soft-delete support and hash indexes
// on both columns for index nested loop joins.

class Relation {
public:
    Relation() = default;

    // Insert tuple (a,b). Returns OK if inserted, DONE if already present
    // (including re-inserting a deleted tuple), FAIL on error.
    Status insert(int a, int b);

    // Mark tuple (a,b) as deleted. Returns OK if marked, DONE if already
    // deleted or not present, FAIL on error.
    Status remove(int a, int b);

    // Full scan: returns reference to the backing list (caller filters deleted).
    const std::list<Row>& get_all_tuples() const;

    // Index lookups: return pointers to rows where the given column matches.
    // May include deleted rows — caller must check the deleted flag.
    std::vector<Row*> first_col_is(int val);
    std::vector<Row*> second_col_is(int val);

private:
    // Backing store — list for pointer stability.
    std::list<Row> tuples_;

    // Dedup map: (col1, col2) → pointer into tuples_ list.
    std::unordered_map<std::pair<int,int>, Row*, PairHash> tuple_map_;

    // Index on first column: col1 value → list of Row pointers.
    std::unordered_map<int, std::vector<Row*>> col1_index_;

    // Index on second column: col2 value → list of Row pointers.
    std::unordered_map<int, std::vector<Row*>> col2_index_;
};

#endif // RELATION_H
