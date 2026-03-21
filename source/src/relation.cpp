#include "relation.h"
#include "common.h"

Status Relation::insert(int a, int b)
{
    auto search = tuple_map_.find(std::pair<int, int>(a, b));

    // If it doesn't exist
    if (search == tuple_map_.end())
    {
        tuples_.push_back({a, b, false});
        tuple_map_[{a, b}] = &tuples_.back();
        col1_index_[a].push_back(&tuples_.back());
        col2_index_[b].push_back(&tuples_.back());
    }
    else if (search->second->deleted)
    { // if deleted before
        search->second->deleted = false;
    }
    else
    {
        return Status::DONE;
    }
    return Status::OK;
}

Status Relation::remove(int a, int b)
{
    auto search = tuple_map_.find(std::pair<int, int>(a, b));
    if (search == tuple_map_.end() || search->second->deleted)
    {
        return Status::DONE;
    }
    search->second->deleted = true;
    return Status::OK;
}

const std::list<Row> &Relation::get_all_tuples() const
{
    return tuples_;
}

std::vector<Row *> Relation::first_col_is(int val)
{
    auto search = col1_index_.find(val);
    if (search == col1_index_.end())
    {
        return {};
    }
    return search->second;
}

std::vector<Row *> Relation::second_col_is(int val)
{
    auto search = col2_index_.find(val);
    if (search == col2_index_.end())
    {
        return {};
    }
    return search->second;
}
