#ifndef DATABASE_H
#define DATABASE_H

#include "relation.h"

#include <string>
#include <unordered_map>

// ── Database ─────────────────────────────────────────────────────────────────
// Collection of named relations.

class Database {
public:
    Database() = default;

    // Returns pointer to relation, or nullptr if it doesn't exist.
    Relation* get_relation(const std::string& name);

    // Creates a new relation with the given name. Returns a reference.
    // If the relation already exists, returns the existing one.
    Relation& create_relation(const std::string& name);

    // Check existence.
    bool has_relation(const std::string& name) const;

private:
    std::unordered_map<std::string, Relation> relations_;
};

#endif // DATABASE_H
