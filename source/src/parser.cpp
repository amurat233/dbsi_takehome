#include "parser.h"

#include <fstream>
#include <iostream> // for file-not-found error
#include <sstream>

std::vector<std::pair<int, int>> parse_csv_file(const std::string &filepath)
{
    std::vector<std::pair<int, int>> result;
    std::ifstream file(filepath);
    if (!file.is_open())
    {
        std::cerr << "Error: cannot open file " << filepath << std::endl;
        return result;
    }

    std::string line;
    while (std::getline(file, line))
    {
        if (line.empty())
            continue;
        std::istringstream ss(line);
        std::string tok1, tok2;
        std::getline(ss, tok1, ',');
        std::getline(ss, tok2);
        result.emplace_back(std::stoi(tok1), std::stoi(tok2));
    }
    return result;
}

std::vector<QueryAtom> parse_query(const std::string &text)
{
    std::vector<QueryAtom> atoms;

    // Scans character by character, splits on "(",")", and "," and removes whitespace.

    size_t i = 0;
    auto skip_ws = [&]()
    {
        while (i < text.size() && std::isspace((unsigned char)text[i]))
            ++i;
    };

    while (i < text.size())
    {
        skip_ws();
        if (i >= text.size())
            break;

        // Read relation name: alphanumeric/underscore up to '('
        size_t name_start = i;
        while (i < text.size() && (std::isalnum((unsigned char)text[i]) || text[i] == '_'))
            ++i;
        if (i == name_start || i >= text.size() || text[i] != '(')
        {
            // Skip junk (e.g. a comma between atoms)
            if (i < text.size())
                ++i;
            continue;
        }
        std::string rel = text.substr(name_start, i - name_start);
        ++i; // consume '('

        // Read term1
        skip_ws();
        size_t t1_start = i;
        while (i < text.size() && text[i] != ',' && text[i] != ')')
            ++i;
        std::string term1 = text.substr(t1_start, i - t1_start);
        // Trim
        {
            size_t a = term1.find_first_not_of(" \t");
            size_t b = term1.find_last_not_of(" \t");
            term1 = (a == std::string::npos) ? "" : term1.substr(a, b - a + 1);
        }

        if (i >= text.size() || text[i] != ',')
        {
            // Malformed atom -> skip
            continue;
        }
        ++i; // consume ','

        // Read term2
        skip_ws();
        size_t t2_start = i;
        while (i < text.size() && text[i] != ')')
            ++i;
        std::string term2 = text.substr(t2_start, i - t2_start);
        {
            size_t a = term2.find_first_not_of(" \t");
            size_t b = term2.find_last_not_of(" \t");
            term2 = (a == std::string::npos) ? "" : term2.substr(a, b - a + 1);
        }

        if (i < text.size() && text[i] == ')')
            ++i; // consume ')'

        if (!rel.empty() && !term1.empty() && !term2.empty())
            atoms.push_back({rel, term1, term2});
    }

    return atoms;
}
