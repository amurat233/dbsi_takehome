#include "parser.h"

#include <fstream>
#include <iostream>
#include <sstream>

// ── parse_csv_file ───────────────────────────────────────────────────────────

std::vector<std::pair<int,int>> parse_csv_file(const std::string& filepath) {
    std::vector<std::pair<int,int>> result;
    std::ifstream file(filepath);
    if (!file.is_open()) {
        std::cerr << "Error: cannot open file " << filepath << std::endl;
        return result;
    }

    std::string line;
    while (std::getline(file, line)) {
        // TODO: implement
        // Parse "int,int" lines.  Skip malformed lines with a warning.
        // Push valid pairs into result.
    }
    return result;
}

// ── parse_query ──────────────────────────────────────────────────────────────

std::vector<QueryAtom> parse_query(const std::string& text) {
    std::vector<QueryAtom> atoms;
    // TODO: implement
    // Parse "R1(s1,t1), R2(s2,t2), ..." into QueryAtom structs.
    // Each term is either a variable (starts with letter) or integer constant.
    return atoms;
}
