#include "relation.h"

// ── insert ───────────────────────────────────────────────────────────────────

Status Relation::insert(int a, int b) {
    // TODO: implement
    // 1. Check tuple_map_ for (a,b).
    //    - If found and not deleted: return DONE (duplicate).
    //    - If found and deleted: unmark deleted, return OK.
    // 2. Otherwise: append Row{a, b, false} to tuples_,
    //    add to tuple_map_, col1_index_, col2_index_.
    return Status::FAIL;
}

// ── remove ───────────────────────────────────────────────────────────────────

Status Relation::remove(int a, int b) {
    // TODO: implement
    // 1. Check tuple_map_ for (a,b).
    //    - If not found or already deleted: return DONE.
    // 2. Mark row as deleted, return OK.
    return Status::FAIL;
}

// ── get_all_tuples ───────────────────────────────────────────────────────────

const std::list<Row>& Relation::get_all_tuples() const {
    return tuples_;
}

// ── first_col_is ─────────────────────────────────────────────────────────────

std::vector<Row*> Relation::first_col_is(int val) {
    // TODO: implement
    // Look up col1_index_[val], return the vector (or empty if not found).
    return {};
}

// ── second_col_is ────────────────────────────────────────────────────────────

std::vector<Row*> Relation::second_col_is(int val) {
    // TODO: implement
    // Look up col2_index_[val], return the vector (or empty if not found).
    return {};
}
