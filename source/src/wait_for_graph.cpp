#include "wait_for_graph.h"

void WaitForGraph::add_edge(const std::string &waiter, const std::string &holder)
{
    adj_[waiter].insert(holder);
}

void WaitForGraph::remove_edges_for(const std::string &txn_id)
{
    adj_.erase(txn_id);
    for (auto &[node, neighbours] : adj_)
        neighbours.erase(txn_id);
}

bool WaitForGraph::detect_cycle(const std::string &start,
                                std::string &youngest_txn) const
{
    // DFS from start. If we reach start again, we have a cycle.
    // Track the path so we can find the youngest node in it.
    std::unordered_set<std::string> visited;
    std::vector<std::string> path;

    std::function<bool(const std::string &)> dfs = [&](const std::string &node) -> bool
    {
        if (node == start && !path.empty())
        {
            // Cycle found: path contains every node in the cycle.
            // Pick the youngest one to roll back.
            youngest_txn = start;
            for (const std::string &txn : path)
                if (is_younger_ && is_younger_(txn, youngest_txn))
                    youngest_txn = txn;
            return true;
        }
        if (visited.count(node))
            return false;

        visited.insert(node);
        path.push_back(node);

        auto it = adj_.find(node);
        if (it != adj_.end())
            for (const std::string &neighbour : it->second)
                if (dfs(neighbour))
                    return true;

        path.pop_back();
        return false;
    };

    return dfs(start);
}

void WaitForGraph::set_age_comparator(AgeFn fn)
{
    is_younger_ = fn;
}
