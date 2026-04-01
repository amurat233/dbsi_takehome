#ifndef COMMON_H
#define COMMON_H

#include <string>
#include <climits>
#include <functional>

// ── Status codes ──────────────────────────────────────────────────────────────

enum class Status { OK, DONE, FAIL, SUSPENDED };

// ── Lock types & status ──────────────────────────────────────────────────────

enum class LockType { SHARED, EXCLUSIVE_ADD, EXCLUSIVE_DELETE, PREDICATE };
enum class LockStatus { ACTIVE, SUSPENDED };

// ── Transaction status ───────────────────────────────────────────────────────

// DONE = idle, waiting for next command (not currently executing anything)
enum class TransactionStatus { ACTIVE, SUSPENDED, DONE };

// ── Action types (for rollback log) ──────────────────────────────────────────

enum class ActionType { ADD, DELETE };

// ── Row ──────────────────────────────────────────────────────────────────────

struct Row {
    int col1;
    int col2;
    bool deleted;
};

// ── ResourceKey ──────────────────────────────────────────────────────────────
// Identifies a lockable resource.  INT_MIN in col1/col2 is the wildcard
// sentinel used for predicate locks:
//   R(a, *)  → { rel="R", a, INT_MIN }
//   R(*, b)  → { rel="R", INT_MIN, b }
//   R(*, *)  → { rel="R", INT_MIN, INT_MIN }

struct ResourceKey {
    std::string rel;
    int col1;
    int col2;

    bool operator==(const ResourceKey& o) const {
        return rel == o.rel && col1 == o.col1 && col2 == o.col2;
    }
};

struct ResourceKeyHash {
    std::size_t operator()(const ResourceKey& k) const {
        std::size_t h1 = std::hash<std::string>{}(k.rel);
        std::size_t h2 = std::hash<int>{}(k.col1);
        std::size_t h3 = std::hash<int>{}(k.col2);
        // Combine hashes
        h1 ^= h2 + 0x9e3779b9 + (h1 << 6) + (h1 >> 2);
        h1 ^= h3 + 0x9e3779b9 + (h1 << 6) + (h1 >> 2);
        return h1;
    }
};

// ── Pair hash (for tuple dedup map in Relation) ─────────────────────────────

struct PairHash {
    std::size_t operator()(const std::pair<int,int>& p) const {
        std::size_t h1 = std::hash<int>{}(p.first);
        std::size_t h2 = std::hash<int>{}(p.second);
        h1 ^= h2 + 0x9e3779b9 + (h1 << 6) + (h1 >> 2);
        return h1;
    }
};

#endif // COMMON_H
