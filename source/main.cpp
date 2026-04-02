#include "common.h"
#include "database.h"
#include "lock_manager.h"
#include "transaction.h"
#include "command.h"
#include "parser.h"

#include <chrono>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>

// Global state objects

static Database db;
static LockManager lm;
static std::unordered_map<std::string, std::unique_ptr<Transaction>> transactions;

static void init()
{
    lm.set_database(&db);
}

// Transaction helpers

static Transaction *find_txn(const std::string &tid)
{
    auto it = transactions.find(tid);
    if (it == transactions.end())
    {
        std::cout << "Transaction " << tid << " does not exist." << std::endl;
        return nullptr;
    }
    return it->second.get();
}

// Command helpers

static void handle_begin(const std::string &tid)
{
    if (transactions.count(tid))
    {
        std::cout << "Transaction " << tid << " already exists." << std::endl;
        return;
    }
    transactions.emplace(tid, std::make_unique<Transaction>(tid));
    std::cout << "Transaction " << tid << " was created." << std::endl;
}

static void handle_commit(const std::string &tid)
{
    Transaction *txn = find_txn(tid);
    if (!txn)
        return;

    txn->start_command_timer();
    txn->commit(lm);
    long long elapsed = txn->get_command_elapsed_ms();
    transactions.erase(tid);
    std::cout << "Transaction " << tid << " was committed." << std::endl;
    std::cout << "Command time:" << std::endl;
    std::cout << elapsed << " ms" << std::endl;
}

static void handle_rollback(const std::string &tid)
{
    Transaction *txn = find_txn(tid);
    if (!txn)
        return;

    txn->start_command_timer();
    txn->rollback(lm, db);
    long long elapsed = txn->get_command_elapsed_ms();
    transactions.erase(tid);
    std::cout << "Transaction " << tid << " was rolled back." << std::endl;
    std::cout << "Command time:" << std::endl;
    std::cout << elapsed << " ms" << std::endl;
}

static void handle_resume(const std::string &tid)
{
    Transaction *txn = find_txn(tid);
    if (!txn)
        return;

    if (txn->get_status() != TransactionStatus::SUSPENDED)
    {
        std::cout << "Transaction " << tid << " was not suspended." << std::endl;
        return;
    }

    std::cout << "Resuming transaction " << tid << "." << std::endl;

    Command *cmd = txn->get_pending_command();
    if (!cmd)
        return;

    txn->set_status(TransactionStatus::ACTIVE);
    Status result = cmd->execute();

    if (result == Status::SUSPENDED)
    {
        txn->set_status(TransactionStatus::SUSPENDED);
        std::cout << "Transaction " << tid << " was suspended." << std::endl;
        return;
    }

    // Command finished, print results.
    cmd->print_result();

    txn->release_pending_command();
    txn->set_status(TransactionStatus::DONE);
    std::cout << "Command time:" << std::endl;
    std::cout << txn->get_command_elapsed_ms() << " ms" << std::endl;
}

static void handle_add(const std::string &tid, const std::string &rel,
                       const std::string &filepath)
{
    Transaction *txn = find_txn(tid);
    if (!txn)
        return;

    if (txn->get_status() == TransactionStatus::SUSPENDED)
    {
        std::cout << "Transaction " << tid << " is suspended." << std::endl;
        return;
    }

    // Create relation if needed.
    if (!db.has_relation(rel))
    {
        db.create_relation(rel);
        std::cout << "Relation " << rel << " was created." << std::endl;
    }

    auto tuples = parse_csv_file(filepath);
    txn->start_command_timer();

    auto cmd = std::make_unique<AddCommand>(*txn, lm, db, rel, tuples);
    txn->set_status(TransactionStatus::ACTIVE);
    Status result = cmd->execute();

    if (result == Status::SUSPENDED)
    {
        txn->set_pending_command(std::move(cmd));
        txn->set_status(TransactionStatus::SUSPENDED);
        std::cout << "Transaction " << tid << " was suspended." << std::endl;
        return;
    }

    cmd->print_result();
    txn->set_status(TransactionStatus::DONE);
    std::cout << "Command time:" << std::endl;
    std::cout << txn->get_command_elapsed_ms() << " ms" << std::endl;
}

static void handle_delete(const std::string &tid, const std::string &rel,
                          const std::string &filepath)
{
    Transaction *txn = find_txn(tid);
    if (!txn)
        return;

    if (txn->get_status() == TransactionStatus::SUSPENDED)
    {
        std::cout << "Transaction " << tid << " is suspended." << std::endl;
        return;
    }

    if (!db.has_relation(rel))
    {
        std::cout << "Relation " << rel << " does not exist." << std::endl;
        return;
    }

    auto tuples = parse_csv_file(filepath);
    txn->start_command_timer();

    auto cmd = std::make_unique<DeleteCommand>(*txn, lm, db, rel, tuples);
    txn->set_status(TransactionStatus::ACTIVE);
    Status result = cmd->execute();

    if (result == Status::SUSPENDED)
    {
        txn->set_pending_command(std::move(cmd));
        txn->set_status(TransactionStatus::SUSPENDED);
        std::cout << "Transaction " << tid << " was suspended." << std::endl;
        return;
    }

    cmd->print_result();
    txn->set_status(TransactionStatus::DONE);
    std::cout << "Command time:" << std::endl;
    std::cout << txn->get_command_elapsed_ms() << " ms" << std::endl;
}

static void handle_query(const std::string &tid, const std::string &query_text)
{
    Transaction *txn = find_txn(tid);
    if (!txn)
        return;

    if (txn->get_status() == TransactionStatus::SUSPENDED)
    {
        std::cout << "Transaction " << tid << " is suspended." << std::endl;
        return;
    }

    auto atoms = parse_query(query_text);
    if (atoms.empty())
    {
        std::cout << "Error: could not parse query." << std::endl;
        return;
    }

    // Check that all referenced relations exist.
    for (const auto &atom : atoms)
    {
        if (!db.has_relation(atom.relation))
        {
            std::cout << "Relation " << atom.relation << " does not exist." << std::endl;
            return;
        }
    }

    txn->start_command_timer();

    auto cmd = std::make_unique<QueryCommand>(*txn, lm, db, atoms);
    txn->set_status(TransactionStatus::ACTIVE);
    Status result = cmd->execute();

    if (result == Status::SUSPENDED)
    {
        txn->set_pending_command(std::move(cmd));
        txn->set_status(TransactionStatus::SUSPENDED);
        std::cout << "Transaction " << tid << " was suspended." << std::endl;
        return;
    }

    cmd->print_result();
    txn->set_status(TransactionStatus::DONE);
    std::cout << "Command time:" << std::endl;
    std::cout << txn->get_command_elapsed_ms() << " ms" << std::endl;
}

// The main processing loop

int main()
{
    init();
    std::string line;
    while (true)
    {
        std::cout << "> " << std::flush;
        if (!std::getline(std::cin, line))
            break;

        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;

        if (cmd == "QUIT")
        {
            std::cout << "Goodbye!" << std::endl;
            break;
        }
        else if (cmd == "BEGIN")
        {
            std::string tid;
            iss >> tid;
            handle_begin(tid);
        }
        else if (cmd == "COMMIT")
        {
            std::string tid;
            iss >> tid;
            handle_commit(tid);
        }
        else if (cmd == "ROLLBACK")
        {
            std::string tid;
            iss >> tid;
            handle_rollback(tid);
        }
        else if (cmd == "RESUME")
        {
            std::string tid;
            iss >> tid;
            handle_resume(tid);
        }
        else if (cmd == "ADD")
        {
            std::string tid, rel, filepath;
            iss >> tid >> rel >> filepath;
            handle_add(tid, rel, filepath);
        }
        else if (cmd == "DELETE")
        {
            std::string tid, rel, filepath;
            iss >> tid >> rel >> filepath;
            handle_delete(tid, rel, filepath);
        }
        else if (cmd == "QUERY")
        {
            std::string tid;
            iss >> tid;
            // Rest of the line is the query text.
            std::string query_text;
            std::getline(iss, query_text);
            // Trim leading whitespace.
            size_t start = query_text.find_first_not_of(" \t");
            if (start != std::string::npos)
                query_text = query_text.substr(start);
            handle_query(tid, query_text);
        }
        else if (!cmd.empty())
        {
            std::cout << "Unknown command: " << cmd << std::endl;
        }
    }

    return 0;
}
