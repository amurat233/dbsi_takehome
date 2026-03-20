#include "database.h"

Relation* Database::get_relation(const std::string& name) {
    auto it = relations_.find(name);
    if (it == relations_.end()) return nullptr;
    return &it->second;
}

Relation& Database::create_relation(const std::string& name) {
    return relations_[name]; // default-constructs if absent
}

bool Database::has_relation(const std::string& name) const {
    return relations_.count(name) > 0;
}
