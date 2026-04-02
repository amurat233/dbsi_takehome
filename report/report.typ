#align(center)[
  #block(text(weight: "bold", size: 2em)[Database Systems Implementation])
  #block(text(size: 1.2em)[Hilary Term 2026 Mini-Project])
  #v(0.5em)
  #block(text(weight: "regular")[1072672])
]

#set enum(indent: 1em)

#set enum(numbering: "a) i)")

---

= Question 1

+ *This subquestion explores the design issues pertaining to the data structures that maintain tuple-level and predicate locks.*
  + *Describe the data structures you will use to manage tuple-level locks and discuss your design rationale. (4 marks)*

    The data structure I will use is the standard hash map lock manager implementation.

    The locks held on a given tuple will be stored in a hashtable, indexed on a struct key `{string rel, int col1, int col2}` with a combined hash on the relation name string and the two integers. For a tuple $R(a,b)$, the key is `{"R", a, b}`. This is a valid index since relation names are unique and the tuple $(a,b)$ is unique within a table. The value `INT_MIN` is reserved as a wildcard sentinel (discussed in 1.a.ii) and is rejected by the system on insertion.

    The hashmap maps directly to a linked list of Lock Control Blocks (LCBs), with one list per resource key.

    Each LCB in the linked list represents a lock request on a given tuple. It has the following fields: Transaction ID (the transaction that requested the lock), Resource Key (the struct key described above), Lock Type (Shared, Exclusive Add, Exclusive Delete, Predicate), Lock Status (Active or Suspended).

    Also, each transaction maintains a list of LCBs it has requested, for efficient release of locks upon commit or rollback.

    For tuple specific locks, each of the following operations would request the following lock (I am aware ADD and DELETE work with files, but assume tuple at a time addition):
    - *ADD \<tid\> \<rel\> \<a,b\>* : An exclusive lock on rel(a,b) for transaction \<tid\>.
    - *DELETE \<tid\> \<rel\> \<a,b\>* : An exclusive lock on rel(a,b) for transaction \<tid\>.
    - *QUERY \<tid\> \<text\>* : For every single tuple $R(a,b)$ accessed by the query, we request a shared lock on $R(a,b)$ for transaction \<tid\>.

  + *Describe the data structures you will use to manage predicate locks necessary to correctly support serialisable transaction isolation and discuss your design rationale. The key issue is that one cannot place a lock on a tuple that currently does not exist in the database but may be inserted in future. You need to devise a way to express with reasonable granularity a condition of the form 'all tuples of the form XYZ are locked'. You should also think about which operations (insertion, deletion, or queries) are required to acquire predicate locks. While overly coarse-grained locking strategies that trivially block all concurrent operations on a relation may be penalised, you are strongly advised to keep your solution simple. (9 marks)*

    For simplicity I will be using the same hashmap that stores tuple locks to store predicate locks. Under the current data model and given the current queries, the only kinds of predicate lock we may ever want to request are $R(a,\*)$, $R(\*,b)$, or $R(\*,\*)$. Here $*$ represents a wildcard, encoded as the reserved sentinel value `INT_MIN` in the integer fields of our struct key. This is driven by the types of queries supported by the database. The only filtering we can do is related to index nest loop joins, as we do not support queries such as `R(a,b) such that a > 2`. This means we may only have the following range queries: scans on entire relations (corresponding to the key `{"R", INT_MIN, INT_MIN}`), or scans within nested loops where some variables are fixed in the outer loops (corresponding to `{"R", a, INT_MIN}` and `{"R", INT_MIN, b}`).

    Under this system an exclusive lock on $R(a,b)$ conflicts with all of $R(a,\*)$, $R(\*,b)$, and $R(\*,\*)$. Also predicate locks are shared, meaning we do not have to check for existing predicates when we are granting a new one. When we want to add $R(a,b)$ to our database, we must check for the existence of any of the previously mentioned predicate locks. On the other hand, when requesting a predicate lock, we must check for any active write locks before granting the lock. The simplest way to do this is to maintain a list of all active `EXCLUSIVE ADD` locks, through which we can iterate. For example, if requesting $R(a,\*)$, we look through this list of active locks for tuples within relation $R$ on tuples with $a$ in the first position.

    Predicate locks are only ever requested by `QUERY` operations, as these are the only ones that create scan reads on database relations. These locks should be requested just before the operation starts a scan over an index, so if we have an inner loop where one of the variables is bound, we would have the following locking structure.

    ```
    request predicate lock R(*,b)
    for <x1,x2> in R where x2 == b:
      request shared lock R(x1,b)
    ```

    We only check for predicate lock conflicts when we have an `ADD` operation. `DELETE` cannot create phantom rows so it does not need to check for predicate locks. It is worth noting that `EXCLUSIVE DELETE` locks do still conflict with `SHARED` read locks, so querying over a deleted row will still lead to suspension, as you'd expect. The overall conflict table looks like this.

    #figure(
      table(
        columns: 5,
        align: center,
        table.header([Held ↓ \ Requested →], [Shared], [Excl Add], [Excl Delete], [Predicate]),
        [*Shared*], [Y], [N], [N], [Y],
        [*Excl Add*], [N], [N], [N], [N],
        [*Excl Delete*], [N], [N], [N], [Y],
        [*Predicate*], [Y], [N], [Y], [Y],
      ),
      caption: [Lock compatibility matrix. Y = compatible, N = conflict. Cross-key conflicts (tuple vs predicate) apply when the tuple falls within the predicate's range.],
    )

    Because our hashmap uses the struct key with `INT_MIN` as the wildcard sentinel, we can easily find the lock queue for a predicate lock by constructing the appropriate key. For example, to check for lock $R(a,\*)$ we simply look up `{"R", a, INT_MIN}`.

    The LCBs for predicate locks are exactly the same as those for regular tuple locks, with the only restriction being that the "Lock Mode" is always "Shared".

    *Cross-key starvation prevention.* For locks on the same resource, queue ordering naturally prevents starvation: a new shared lock request will not be granted if a suspended exclusive request is ahead of it in the queue. However, predicate locks and tuple-level add locks reside on different resource keys (e.g. $R(a,\*)$ vs $R(a,b)$), so they live in separate queues with no inherent ordering between them. This creates a starvation risk: a suspended add request could be indefinitely blocked if new predicate locks keep being granted on the overlapping range. To address this, each LCB is assigned a monotonically increasing global sequence number at creation time. When checking cross-key conflicts, the system also considers _suspended_ locks from other transactions that have a lower sequence number (i.e. were requested earlier). This ensures that a newer predicate lock will not be granted ahead of an older suspended add lock that conflicts with it, and vice versa.

  + *Describe the functions that your data structures for lock management should expose to the rest of the system to support tuple-level and predicate locking. You should present the function signatures, describe in a few sentences what each function does, outline a possible implementation, and discuss how your functions behave when lock conflicts are encountered. Recall that your system is supposed to eagerly detect deadlocks and roll back the youngest transaction involved in a lock cycle. You may, but are not required to provide pseudo-code for function implementation. (6 marks)*

    The lock manager would need to expose the following functions:

    - `Status request_lock(Transaction& transaction, LockType type, ResourceKey resource_id, std::list<LCB>::iterator& lcb_out)` — Requests a lock of the given type (read, add, delete, or predicate) on the given resource for the given transaction. If the lock can be granted immediately, it is made active and `OK` is returned. If a conflict exists, the system runs deadlock detection on the wait-for graph. If a deadlock is detected, the youngest transaction in the cycle is rolled back and deleted, the rollback procedure is handled by the transaction, but it involves the transaction requesting all of its locks to be released. If no deadlock is found, the LCB is added to the queue with status suspended and `SUSPENDED` is returned. The output parameter `lcb_out` provides an iterator to the created LCB, which the transaction stores for later release and upgrade requests. If `request_lock()` is called by a transaction for a lock it has already requested and which has been granted, then we ignore and return `DONE`, if it is for a lock that was previously suspended, we attempt to grant that lock without changing its position in the queue and proceed as expected.

      When checking for conflicts, the function considers both tuple-level and predicate-level locks. For an exclusive lock on R(a,b) requested by an ADD, it checks for conflicting predicate locks at R(a,\*), R(\*,b), and R(\*,\*). For a predicate lock request, it scans the list of active exclusive add locks for any that fall within the predicate's range.

    - `Status upgrade_lock(std::list<LCB>::iterator& lcb)` — Upgrades a shared lock to an exclusive lock. Done by removing the shared lock and requesting a new exclusive lock which gets added to the back of the queue of shared locks (i.e. it should be the first transaction to get an exclusive lock on that resource, all other active shared locks on that resource must be released first). If no conflicting locks remain, the lock is granted and `OK` is returned. Otherwise, deadlock detection and suspension follow the same logic as `request_lock`.

    - `Status release_lock(std::list<LCB>::iterator& lcb)` — Releases the lock pointed to by the given iterator by erasing it from the resource's LCB queue. In order to prevent any dangling pointers, we must also remove it from the registry of `EXCLUSIVE ADD` locks. The transaction is responsible for iterating through its own list of held locks and calling this function for each one during commit or rollback. Returns `OK` if the release is successful, `FAIL` otherwise. Note, when we release we do not automatically grant locks to the next LCB in queue, this is done by rerequesting any suspended locks.


+ *This subquestion explores the design issues pertaining to the data structures that store and index data of one relation in main memory. Remember that relations in your system are sets that cannot contain duplicate tuples, that tuple deletion should be implemented by marking a tuple as deleted, that updates made in a transaction may need to be rolled back, and that queries should be evaluated using index nested loop joins.*
  + *Describe your data structure for data indexing and discuss your design rationale. (4 marks)*

    I will be using the following data structures for my data storage and indexing:
    - A `List` of `<int,int,bool>` tuples to store all the data in the relation. The boolean at the end is `True` if the tuple has been deleted. The choice of list vs vector is justified because this maintains pointer integrity as the tuples do not move in memory.
    - A hashmap from `<int,int>` to a pointer to the original tuple to prevent duplicates. This also has the added benefit that if we want to add something that has been deleted earlier we just change the deleted flag back easily, allowing for O(1) reinsertions and insertions.
    - A hashmap from `<int>` to a list of tuple pointers. This maps integers to a list of all tuples where that integer is in the *first* column.
    - A hashmap from `<int>` to a list of tuple pointers. This maps integers to a list of all tuples where that integer is in the *second* column.

    The choice of hashmap for our index is justified by the lack of range queries. The only reason we need an index is to filter bound variable within our index nested loop join, which is an equality constraint. So to evaluate `for <x1,x2> in R where x2 == b` we simply do `for <x1,x2> in R.col2map['b']` where `R.col2map` is our hashmap indexed on the value of the second column.

  + *Describe functions that you believe your data structure should expose to the rest of the system. You should present the function signature and describe in a few sentences what each function is supposed to do. (2 marks)*
    - `Status insert(int a, int b)` - Inserts the tuple \<a,b> into the relation, returns `OK` if inserted successfully, `DONE` if already present in relation, `FAIL` otherwise.
    - `Status delete(int a, int b)` - Deletes (marks as deleted) tuple \<a,b> from the relation. `OK` if successful, `DONE` if already deleted or not present, `FAIL` otherwise.
    - `const std::list<Row>& get_all_tuples` - Returns the a reference to the list of all the tuples, used for scans of the entire dataset, such as for the outermost loop of an INLJ.
    - `list<row*> first_col_is(int b)` and `list<row*> second_col_is(int b)` - These are functions for accessing our index hashmaps. They return a list of pointers to the tuples. May include deleted rows, it is the responsibility of the caller to filter out deleted rows. Returns empty list if it cannot find the index in the map.

    Note, rollbacks are managed by the transaction, not by the relations, hence no mention here.
+ *Present the pseudo-code of an algorithm that can answer a query inside a transaction by index nested loop joins using the functions from your answers to Questions 1(a) and 1(b). You should not worry about query planning: you can use the join order given in the input. Discuss in a few sentences in your report how you handle cases when required locks cannot be established, as well as how you deal with suspending query evaluation. (8 marks)*

  Suppose we have the following query: $R_1 (x_1,y_1),R_2 (x_2,y_2),...,R_(n)(x_n,y_n)$. Where ${R_i}_(i=1)^n$ not necessarily unique and ${x_i,y_i}$ are either variables or constants.

  In order to support suspension, I decided that the best approach would be to use the Iterator pattern to maintain query state. Upon calling next the iterator tries to fetch the next output tuple, while also requesting all necessary locks before outputing.

  If any lock is not granted, it lets the caller know and doesn't progress its state. Also, since the transaction class must keep track of all the locks it has requested, the iterator is also responsible for adding all requested locks to this list. Note that we do not have any logic for rollback here, as initialising rollback is handled by the lock manager, and the rollback itself is orchestrated by another part of the transaction code.

  The transaction class will have two functions, `start_query` which initialises the `QueryIterator` class and loops through it as far as it can until either completing the query or suspension. If the transaction becomes suspended, it also has a `resume_query` funtion which continues looping through the existing `QueryIterator` class until the end of the query or until we become suspended again.

  And here is the pseudocode for the iterator logic, we maintain a variable `level` to represent how deep in the for loop we are. The main logic is based around maintaining a dictionary `bindings` which maps variable names in the query to anything they have been bound to in outer levels of the loop:

  ```java
  class QueryIterator:

      function init(atoms[], txn, lock_manager):
          query_atoms = atoms
          n = atoms.length
          level = 0
          bindings = {}
          cursors = new Array(n, uninitialized)
          bound_at_level = new Array(n, empty list)

          // Constants are pre-bound so they behave identically to variables
          for each term in atoms:
              if term is an integer constant c:
                  bindings[c] = int(c)

      function next(result_out):
          while level >= 0:
              // This means we are at the inner most loop, so can output
              if level == n:
                  result_out = copy(bindings)
                  level = level - 1
                  remove_bindings(bindings, bound_at_level[level])
                  cursors[level].advance()
                  return OK

              atom = query_atoms[level]

              // This means we have to advance one layer deeper into nested loop
              // so we have to request a predicate lock.
              if cursors[level] is uninitialized:
                  status = request_lock(
                    txn,
                    Predicate,
                    predicate_key(atom, bindings) // Outputs predicate ResourceKey.
                  )
                  if status == SUSPENDED: return SUSPENDED
                  if status == FAIL: return FAIL
                  cursors[level] = open cursor via
                      R.first_col_is() /
                      R.second_col_is() /
                      R.get_all_tuples()

              // This means the for loop at the current level has reached the end,
              // so we get rid of that iterator and move out one level.
              if cursors[level].is_at_end():
                  cursors[level] = uninitialized
                  level = level - 1
                  if level >= 0:
                      remove_bindings(bindings, bound_at_level[level])
                      cursors[level].advance()
                  continue

              tuple = cursors[level].get_current_tuple()

              // tuple_key outputs a ResourceKey {"R", a, b} for tuple R(a,b)
              status = request_lock(txn, Shared, tuple_key(atom, tuple))
              if status == SUSPENDED: return SUSPENDED
              if status == FAIL: return FAIL

              if tuple.is_deleted or not consistent with bindings:
                  cursors[level].advance()
                  continue

              extend bindings, record bound_at_level[level]
              level = level + 1

          return DONE
  ```
+ *Present the pseudo-code of an algorithm for adding one tuple to a relation in the context of a transaction. (2 marks)*
  ```java
  function add(R,a,b):
      // ... Check for existence of R and other basic error checking

      // request_lock internally checks predicate conflicts for EXCLUSIVE_ADD
      status = request_lock(txn, EXCLUSIVE_ADD, ResourceKey("R", a, b))
      if status == SUSPENDED: return SUSPENDED
      if status == FAIL: return FAIL

      // lock granted so can add
      insert_status = R.insert(a,b);

      // If action taken then we must store for rollback
      if insert_status == OK:
          self.actions.append(ADD, R, a, b)
      return insert_status
  ```
+ *Present the pseudo-code of an algorithm for deleting one tuple from a relation in the context of a transaction. (2 marks)*

  ```java
  function delete(R,a,b):
    // ... Check for existence of R and other basic error checking

      status = request_lock(txn, EXCLUSIVE_DELETE, ResourceKey("R", a, b))
      if status == SUSPENDED: return SUSPENDED
      if status == FAIL: return FAIL

      // lock granted so can delete
      delete_status = R.delete(a,b);

      // If action taken then we must store for rollback
      if delete_status == OK:
          self.actions.append(DELETE, R, a, b)
      return delete_status
  ```
+ *Present the pseudo-code of an algorithm for committing a transaction. (2 marks)*

  ```java
  function commit():
      if self.status != DONE:
          return FAIL //Connot commit if we are in the middle of an operation.
      for lock in self.locks:
          lock_manager.release(lock)

      // ...delete self and clean memory

  ```
+ *Present the pseudo-code of an algorithm for rolling back a transaction. (2 marks)*

  ```java
  function rollback():
      // The only changes we can make to the db is adding and deleting tuples.
      // So, those are the only actions we have to revert.
      // NOTE: WE ONLY ADD ACTIONS THAT CHANGED STATE TO self.actions, so if we
      // tried to add something and got a DONE status code indicating no action,
      // such as when adding an existing tuple, this should not be recorded in
      // actions.
      for (action_type, R, a, b) in self.actions.reversed():
          if action_type == ADD:
              R.delete(a,b)
          else if action_type == DELETE:
              R.add(a,b)
      for lock in self.locks:
          lock_manager.release(lock)

      // ...delete self and clean memory
  ```

= Question 2

_See source code provided_

= Question 3

+ *You should evaluate your system using the following test protocol and summarise your test results using the format shown in Table 1.*
  + *Start a transaction, import all data, and roll back the transaction. Record the total importation time and the rollback time.*
  + *Start a transaction, import all data, and commit the transaction. Record the total importation time and the commit time.*
  + *Start a transaction, evaluate all queries, and commit the transaction. For each query, record the number of answers and the evaluation time. Furthermore, record the commit time.*
  + *For each update file, start a fresh transaction and delete the data in the file, but leave the transaction open. Once you have processed all files, roll back all transactions. Record the total deletion times and the total rollback times.*
  + *Start a fresh transaction, delete all update files, and commit the transaction. Record the total deletion time and the commit time.*
  + *Start a transaction, evaluate all queries, and commit the transaction. For each query, record the number of answers and the evaluation time. Furthermore, record the commit time. (10 marks)*

#set align(center)

#let xx(v) = if v == "" { [] } else { align(right, [#v]) }
#let yy(v) = if v == "" { [] } else { align(right, [#v]) }

#table(
  columns: (auto, auto, 6em, 6em),
  align: (left, left, right, right),
  stroke: none,

  // Header
  table.hline(stroke: 1pt),
  table.header([], [Action], [Time (ms)], [\# of Answers]),
  table.hline(stroke: 0.5pt),

  // Step 1
  table.cell(rowspan: 2)[Step 1],
  [Import:], [34938], [],
  [Rollback:], [14536], [],
  table.hline(stroke: 0.5pt),

  // Step 2
  table.cell(rowspan: 2)[Step 2],
  [Import:], [20288], [],
  [Commit:], [10408], [],
  table.hline(stroke: 0.5pt),

  // Step 3 queries + commit
  table.cell(rowspan: 15)[Step 3],
  [Query 1:], [3], [4],
  [Query 2:], [767], [264],
  [Query 3:], [0], [6],
  [Query 4:], [0], [34],
  [Query 5:], [1], [719],
  [Query 6:], [687], [1048532],
  [Query 7:], [0], [67],
  [Query 8:], [33], [7790],
  [Query 9:], [5055], [27247],
  [Query 10:], [0], [4],
  [Query 11:], [0], [224],
  [Query 12:], [1], [15],
  [Query 13:], [1], [472],
  [Query 14:], [632], [795970],
  [Commit:], [2024], [],
  table.hline(stroke: 0.5pt),

  // Step 4
  table.cell(rowspan: 2)[Step 4],
  [Deletion:], [636], [],
  [Rollback:], [428], [],
  table.hline(stroke: 0.5pt),

  // Step 5
  table.cell(rowspan: 2)[Step 5],
  [Deletion:], [934], [],
  [Commit:], [341], [],
  table.hline(stroke: 0.5pt),

  // Step 6 queries + commit
  table.cell(rowspan: 15)[Step 6],
  [Query 1:], [0], [0],
  [Query 2:], [0], [0],
  [Query 3:], [0], [0],
  [Query 4:], [0], [0],
  [Query 5:], [0], [0],
  [Query 6:], [652], [923871],
  [Query 7:], [0], [0],
  [Query 8:], [19], [4040],
  [Query 9:], [4339], [22522],
  [Query 10:], [0], [0],
  [Query 11:], [0], [186],
  [Query 12:], [1], [9],
  [Query 13:], [1], [413],
  [Query 14:], [597], [701364],
  [Commit:], [1475], [],
  table.hline(stroke: 1pt),
)

#set align(left)


+ *Discuss the performance of your system in a few sentences. In particular, comment on how the number of open transactions affects the scalability of your system. (5 marks)*
