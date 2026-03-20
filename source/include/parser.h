#ifndef PARSER_H
#define PARSER_H

#include "command.h"

#include <string>
#include <utility>
#include <vector>

// ── CSV parsing ──────────────────────────────────────────────────────────────

// Parse a CSV file of (int,int) pairs.  Skips malformed lines with a warning.
std::vector<std::pair<int,int>> parse_csv_file(const std::string& filepath);

// ── Query parsing ────────────────────────────────────────────────────────────

// Parse a query string like "R(x,y), S(y,z)" into a vector of QueryAtoms.
std::vector<QueryAtom> parse_query(const std::string& text);

#endif // PARSER_H
