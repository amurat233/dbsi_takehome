**Major Components**

- **Main Loop / Parser** - reads commands, creates Command objects, dispatches to Transaction Manager
- **Transaction Manager** - map of `tid -> Transaction`, handles BEGIN/COMMIT/ROLLBACK/RESUME
- **Lock Manager** - single unified manager handling both tuple and predicate locks, contains the wait-for graph logic
- **Database** - stores relations, each relation is a set of tuples with a deleted flag and an index

---

**Transaction Object**

- `tid`, `status` (ACTIVE/SUSPENDED), `start_time`
- `current_command` - pointer to current AddCommand/DeleteCommand/QueryCommand
- `lcb_chain` - list of all locks held
- `tuples_inserted`, `tuples_deleted` - for rollback

---

**Command Objects** (virtual base class with `execute()`/`resume()`)

- **AddCommand** - acquires tuple write lock, calls database insert, records in `tuples_inserted`
- **DeleteCommand** - acquires tuple write lock, marks tuple deleted, records in `tuples_deleted`
- **QueryCommand** - acquires predicate locks outside loops, tuple read locks inside loops, stores `vector<index>` for suspension/resumption

---

**Lock Manager**

- Single unified hashmap: `unordered_map<string, RCB>` where keys are space-separated strings:
  - Tuple lock: `"R 2 11"`
  - Predicate lock (col1 bound): `"R 2 *"`
  - Predicate lock (col2 bound): `"R * 11"`
  - Predicate lock (full relation): `"R * *"`
- Each RCB has a queue of LCBs (transaction, lock mode, lock status)
- On write lock request for `R(a,b)`, checks for conflicting predicate locks at `"R a *"`, `"R * b"`, `"R * *"`
- Wait-for graph built from both tuple and predicate lock conflicts
- On conflict: run deadlock detection, either suspend or rollback youngest transaction

---

**Database**

- `unordered_map<string, Relation>` mapping relation name to relation
- Each relation has an index (hashmap on first column) for efficient nested loop join probing
- Tuples have a `deleted` flag, never physically removed

---

**Lock Acquisition in Query Evaluation**

```
acquire lock("R1 * *")
for i in R1:
    acquire lock("R1 a b")  // actual tuple
    acquire lock("R2 i.y *")
    for j in R2 where j.first == i.y:
        acquire lock("R2 a b")  // actual tuple
        acquire lock("R3 j.z *")
        for k in R3 where k.first == j.z:
            acquire lock("R3 a b")  // actual tuple
            output result
```

---

Does this look good, or anything to revisit?
