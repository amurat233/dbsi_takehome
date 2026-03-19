MSc in Advanced Computer Science
FHS Computer Science; Mathematics and Computer Science;
Computer Science and Philosophy.

DATABASE SYSTEMS IMPLEMENTATION

Hilary Term 2026

Submission deadline 12 noon, Wednesday 15th April 2026, via Inspera.

There is a total of 100 marks available for this paper, you should attempt all parts of the paper.

NB: You must not discuss this examination paper with anyone.

General Considerations. This exam paper consists of three questions, and you should attempt to answer all of them. A total of 100 marks are available for this paper. Read the entire assignment before attempting to answer any questions in order to have a full picture of all aspects of the assignment.

1

TURN OVER

---

Objective and Assignment Description

This assignment involves designing and implementing a simple database system that can process a series of commands that start, commit, or roll back a transaction, insert or delete data in the context of a transaction, or evaluate a query in the context of a transaction. Your system must implement serialisable transaction isolation using the strict two-phase locking protocol. Before presenting the specific questions, this section describes in more detail the behaviour of your system. You will find two appendices at the end of this assignment: Appendix A presents a commented example that clarifies the system requirements and interaction, and Appendix B contains advice about the development of your system, as well as instructions for submitting your answers. You should study both in detail before attempting to answer the questions.

Data Model and Query Language. Your system should handle only relations with two integer-valued columns. Relations must be sets that is, they can contain a tuple just once. Inserting a tuple into a relation that already contains the respective tuple, or deleting a tuple from a relation that does not contain the respective tuple should have no effect.

Your system must implement a simple SQL-inspired query language. A query has the form
$R_1(s_1,t_1),..., R_n(s_n, t_n)$,
where, for each $i\in\{1,...,n\}$, symbol $R_i$ is a relation name, and $s_i$ and $t_i$ are terms (i.e., a variable or an integer). Syntactically, a variable is a mixture of numbers and letters starting with a letter. For example, query friend(1,x), friend(x,y) retrieves all assignments of variables x and y such that the person represented by integer 1 has a friend x, and x has friend y. If the friend relation is populated by tuples (1,2), (2,2), (2,3), (2,4), and (3,5), then the above query has answers $\{x\mapsto2,y\mapsto2\}$ (note that the values of y and x are allowed to coincide), $\{x\mapsto2,y\mapsto3\}$, and $\{x\mapsto2,y\mapsto4\}$. Note also that table references can contain repeated variables. For example, query friend(x,x) is valid and it returns $\{x\mapsto2\}$

System Requirements. Your system must be a single-threaded process that simulates concurrent access and provides a shell-like user interface as described next.

- The BEGIN <tid> command starts a transaction with identifier <tid>, where the transaction ID is a case-sensitive space-free string. The system should report an error if a transaction called <tid> already exists.
- The following commands to update the database or query its state.
  - ADD <tid> <rel> <file> instructs the system to read <file> and add it to a relation <rel> in transaction called <tid>. If relation <rel> does not yet exist, the system should create a new relation; otherwise, the data is appended to the existing relation. File <file> should contain tuples to add in the CSV format with no header that is, each line should contain a pair of integers separated by a comma. Your system should skip any malformed lines and just print out a warning. Any duplicate tuples should be skipped during import. When importation finishes, the system should print the number of imported tuples.
  - DELETE <tid> <rel> <file> behaves analogously but deletes data from relation <rel>. The system should report an error if the relation does not exist, it should skip any missing

2

---

tuples, and it should print the number of actually deleted tuples when deletion finishes. You should implement deletion by marking a tuple as deleted that is, you do not need to worry about freeing memory in your data structures. Note, however, that any tuples marked as deleted may still be encountered during command processing and must be locked before being skipped.

- QUERY <tid> <text> evaluates a query specified by <text> in transaction <tid>. The system should report an error if a relation mentioned in the query does not exist, it should print all answers as it produces them, and it should also print the total number of answers when query evaluation finishes. Queries must be evaluated using index nested loop joins. Each query should be evaluated using the join order as entered by the user that is, you do not need to worry about query planning.

* Transaction isolation must be serialisable and should be realised using the strict two-phase locking protocol with tuple-level granularity. Thus, processing the ADD and DELETE command will require acquiring write locks, and the QUERY command will require acquiring read locks. A tuple should be locked at the point it is accessed (i.e., inserted, deleted, or inspected during query evaluation). The key difficulty is to properly prevent phantom rows, which will require you to develop some form of predicate locks.
* To simulate concurrent access, your system must be able to suspend processing of the ADD, DELETE, and QUERY commands. Specifically, when a command running on transaction <tid> fails to acquire a lock, your system should run a deadlock detection algorithm that considers both tuple and predicate locks in a single wait-for graph. If there is no deadlock, transaction <tid> should be suspended that is, command execution should be temporarily interrupted to give other transactions a chance to progress. If a deadlock is detected, your system should roll back the youngest transaction (i.e., the transaction that started most recently) involved in the deadlock; if <tid> is not the youngest transaction, the command running on it should continue executing.
* An attempt to run a fresh ADD, DELETE, or QUERY command on a previously suspended transaction (i.e., on a transaction with a pending command whose execution has not yet finished) must result in an error. A previously suspended transaction can be resumed using the RESUME <tid> command. The command running on transaction <tid> should continue running from the point where the execution was suspended earlier. The command can be suspended again if it again fails to acquire a lock. An attempt to resume a transaction that was not suspended should result in an error.
* When a command finishes, your system should print the total running time for the command in milliseconds, which is simply the difference between the system time at the end and the start of processing. Thus, the suspended time contributes to the overall time.
* The COMMIT <tid> command commits the transaction <tid>, which involves releasing all locks held by the transaction.
* The ROLLBACK <tid> command rolls back the transaction <tid>, which involves restoring the database to the logical state before the transaction started and releasing all locks held by the transaction. You do not need to remove any relations created during the transaction, and you do not need to remove any tuples inserted during a transaction. However, you need to restore each tuple to its state before the transaction.
* Command QUIT should terminate the running process.

3

TURN OVER

---

Question 1

Question 1 explores various issues related to the design of key components of your system. You should include your answers to the following subquestions in your report. Most questions involve describing a data structure, discussing your design choices, and/or writing pseudo-code. You should keep your answers short and to the point: all questions can be answered in a few short paragraphs. Your pseudo-code should be presented at the 'right' level of abstraction that is, you should skip obvious details (e.g., low-level hash table operations) and focus on 'core' aspects of the assignment. When describing your designs, you may include a UML class diagram if you find it useful (but you are not required to do so).

(a) This subquestion explores the design issues pertaining to the data structures that maintain tuple-level and predicate locks.
(i) Describe the data structures you will use to manage tuple-level locks and discuss your design rationale. (4 marks)
(ii) Describe the data structures you will use to manage predicate locks necessary to correctly support serialisable transaction isolation and discuss your design rationale. The key issue is that one cannot place a lock on a tuple that currently does not exist in the database but may be inserted in future. You need to devise a way to express with reasonable granularity a condition of the form 'all tuples of the form XYZ are locked'. You should also think about which operations (insertion, deletion, or queries) are required to acquire predicate locks. While overly coarse-grained locking strategies that trivially block all concurrent operations on a relation may be penalised, you are strongly advised to keep your solution simple. (9 marks)
(iii) Describe the functions that your data structures for lock management should expose to the rest of the system to support tuple-level and predicate locking. You should present the function signatures, describe in a few sentences what each function does, outline a possible implementation, and discuss how your functions behave when lock conflicts are encountered. Recall that your system is supposed to eagerly detect deadlocks and roll back the youngest transaction involved in a lock cycle. You may, but are not required to provide pseudo-code for function implementation. (6 marks)

(b) This subquestion explores the design issues pertaining to the data structures that store and index data of one relation in main memory. Remember that relations in your system are sets that cannot contain duplicate tuples, that tuple deletion should be implemented by marking a tuple as deleted, that updates made in a transaction may need to be rolled back, and that queries should be evaluated using index nested loop joins.
(i) Describe your data structure for data indexing and discuss your design rationale. (4 marks)
(ii) Describe functions that you believe your data structure should expose to the rest of the system. You should present the function signature and describe in a few sentences what each function is supposed to do. (2 marks)

4

---

(c) Present the pseudo-code of an algorithm that can answer a query inside a transaction by index nested loop joins using the functions from your answers to Questions 1(a) and 1(b). You should not worry about query planning: you can use the join order given in the input. Discuss in a few sentences in your report how you handle cases when required locks cannot be established, as well as how you deal with suspending query evaluation. (8 marks)
(d) Present the pseudo-code of an algorithm for adding one tuple to a relation in the context of a transaction. (2 marks)
(e) Present the pseudo-code of an algorithm for deleting one tuple from a relation in the context of a transaction. (2 marks)
(f) Present the pseudo-code of an algorithm for committing a transaction. (2 marks)
(g) Present the pseudo-code of an algorithm for rolling back a transaction. (2 marks)

Question 2

Based on your designs from Question 1, implement a prototype system described at the beginning of this assignment. The system should be provided as a single executable. You should structure your solution into the following components, each of which will be marked separately.

(a) Locking data structures and functions from your answer to Question 1(a) (12 marks)
(b) Relation indexing data structures from your answer to Question 1(b) (12 marks)
(c) The query answering algorithm from your answer to Question 1(c) (12 marks)
(d) The algorithm for inserting tuples from your answer to Question 1(d) (2 marks)
(e) The algorithm for deleting tuples from your answer to Question 1(e) (2 marks)
(f) The algorithm for committing a transaction from your answer to Question 1(f) (2 marks)
(g) The algorithm for rolling back a transaction from your answer to Question 1(g) (2 marks)

During assessment, your system will be compiled and tested for correctness and efficiency. A sequence of commands similar to the one shown in Appendix A will be run to check whether your system implements serialisable transaction isolation and query evaluation correctly. Your system will also be run on the benchmark queries from Question 3 to check the performance of data importation and query answering. Your mark will be based on the performance your system exhibits, as well as clarity and succinctness of your code.

5

TURN OVER

---

Question 3

This question is about evaluating the performance of your system. You should use the benchmark data provided at the following address:
https://krr-nas.cs.ox.ac.uk/2026/DBSI-exam/
From this Web page, you should download the DBSI-2026.zip file that contains three directories. The data directory contains 21 data files whose names determine the relation name. The updates directory contains 10 files named nn-<rel>, each containing a subset of the data in relation <rel>. All files for the same relation are mutually disjoint. The queries directory contains 14 files with queries over the relations in the database.

(a) You should evaluate your system using the following test protocol and summarise your test results using the format shown in Table 1.
(i) Start a transaction, import all data, and roll back the transaction. Record the total importation time and the rollback time.
(ii) Start a transaction, import all data, and commit the transaction. Record the total importation time and the commit time.
(iii) Start a transaction, evaluate all queries, and commit the transaction. For each query, record the number of answers and the evaluation time. Furthermore, record the commit time.
(iv) For each update file, start a fresh transaction and delete the data in the file, but leave the transaction open. Once you have processed all files, roll back all transactions. Record the total deletion times and the total rollback times.
(v) Start a fresh transaction, delete all update files, and commit the transaction. Record the total deletion time and the commit time.
(vi) Start a transaction, evaluate all queries, and commit the transaction. For each query, record the number of answers and the evaluation time. Furthermore, record the commit time.
(10 marks)

(b) Discuss the performance of your system in a few sentences. In particular, comment on how the number of open transactions affects the scalability of your system. (5 marks)

Appendix A: An Example of System Interaction

Assume that the following files are present in your file system and are populated as shown.

| R1.csv | R2.csv | S1.csv | S2.csv | S3.csv | S4.csv |
| ------ | ------ | ------ | ------ | ------ | ------ |
| 1,2    | 3,4    | 2,11   | 6,15   | 4,13   | 6,16   |
| 3,4    |        | 2,12   |        |        |        |
| 5,6    |        | 4,13   |        |        |        |
|        |        | 4,14   |        |        |        |

6

---

Table 1: The Format for Reporting Evaluation Results

|        | Action                         | Time (ms)      | # of Answers |
| ------ | ------------------------------ | -------------- | ------------ |
| Step 1 | Import:<br>Rollback:           | XX<br>XX       |              |
| Step 2 | Import:<br>Commit:<br>Query 1: | XX<br>XX<br>XX | <br><br>yy   |
| Step 3 | Query 14:<br>Commit:           | XX<br>XX       | yy           |
| Step 4 | Deletion:<br>Rollback:         | XX<br>XX       |              |
|        | Deletion:                      | XX             |              |
| Step 5 | Commit:                        | XX             |              |
|        | Query 1:                       | XX             | yy           |
| Step 6 | Query 14:<br>Commit:           | XX<br>XX       | yy           |

The following series of commented snippets of inputs and system outputs illustrates a possible interaction with your system. Note that the output may depend on the order in which tuples are accessed during processing. The output shown assumes that all tuples are stored and processed as shown above. Your implementation is allowed to access tuples in a different order and thus produce a different output, as long as transactions are correctly serialised.

▷ No transaction is active when the system starts.

> ADD T1 R R1.csv
> Transaction T1 does not exist.
> COMMIT T1
> Transaction T1 does not exist.
> ROLLBACK T1
> Transaction T1 does not exist.
> RESUME T1
> Transaction T1 does not exist.

▷ Data can be imported in the context of a transaction, and relations are created as needed.

> BEGIN T1
> Transaction T1 was created.
> ADD T1 R R1.csv
> Relation R was created.
> Tuples added:
> 3
> Command time:
> 5 ms
> ADD T1 S S1.csv
> Relation S was created.
> Tuples added:
> 4
> Command time:
> 10 ms

▷ Transaction T1 still exists and is not suspended.

> RESUME T1
> Transaction T1 was not suspended.

7

TURN OVER

---

▷ We can use T1 to evaluate a query.

> QUERY T1 R(X,Y), S(Y,Z)
> 1,2,11
> 1,2,12
> 3,4,13
> 3,4,14
> Number of answers:
> 4
> Command time:
> 1 ms

▷ Transaction T2 attempts to delete tuple (3, 4) in relation R and is suspended: transaction T1 is still active and has locked tuple (3, 4) during insertion.

> BEGIN T2
> Transaction T2 was created.
> DELETE T2 R R2.csv
> Transaction T2 was suspended.

▷ Resuming transaction T2 restarts deletion, but the command is immediately suspended since tuple (3, 4) is still locked.

> RESUME T2
> Resuming transaction T2.
> Transaction T2 was suspended.

▷ Committing transaction T1 releases all locks held by the transaction.

> COMMIT T1
> Transaction T1 was committed.

▷ Transaction T2 can now be resumed, and deletion finishes.

> RESUME T2
> Resuming transaction T2.
> Tuples deleted:
> 1
> Command time:
> 10 ms

▷ Transaction T2 is still active, and it reflects the modifications made by the transaction.

> QUERY T2 R(X,Y), S(Y,Z)
> 1,2,11
> 1,2,12
> Number of answers: 2
> Command time:
> 1 ms

▷ Transaction T2 still holds the write lock on the tuple (3,4) in relation R. Transaction T3 produces the answers for tuple (1,2) from R and then tries to lock tuple (3, 4) and is suspended. Your system's output could differ if tuple (3, 4) is processed before (1,2).

> BEGIN T3
> Transaction T3 was created.
> QUERY T3 R(X,Y), S(Y,Z)
> 1,2,11
> 1,2,12
> Transaction T3 was suspended.

8

---

▷ Transaction T2 is committed so it releases all locks.

> COMMIT T2
> Transaction T2 was committed.

▷ Transaction T3 can now finish evaluation. Since we never physically delete tuples, relation R contains tuple (3,4) marked as deleted. Query evaluation locks this tuple and skips it.

> RESUME T3
> Resuming transaction T3.
> Number of answers: 2
> Command time:
> 10 ms
> COMMIT T3
> Transaction T3 was committed.

▷ No transaction is active at the moment, and the database contains tuples (1,2) and (5,6) in relation R, and tuples (2,11), (2, 12), (4, 13), and (4, 14) in relation S. Transactions can access this data in parallel.

> BEGIN T4
> Transaction T4 was created.
> QUERY T4 R(X,Y),
> S(Y,Z)
> 1,2,11
> 1,2,12
> Number of answers:
> 2
> Command time:
> 1 ms
> BEGIN T5
> Transaction T5 was created.
> QUERY T5 R(X,Y),
> S(Y,Z)
> 1,2,11
> 1,2,12
> Number of answers:
> 2
> Command time:
> 1 ms

▷ If T5 were to insert (6, 15) into relation S, this would violate serialisability: if T4 evaluated the query again, it would see the phantom row (5,6,15). Transaction T5 is thus suspended. Achieving this behaviour requires a predicate lock on S: there was nothing for T4 and T5 to lock during query evaluation. Hence, you must find a way to associate with relation S information about what kind of insertion could affect query answers in concurrent transactions.

> ADD T5 S S2.csv
> Transaction T5 was suspended.

However, deleting (4, 13) from S is allowed: assuming tuples are accessed in the order shown in the files, query evaluation in neither T4 nor T5 has touched any tuple of S with 4 in the first component.

> BEGIN T6
> Transaction T6 was created.
> DELETE T6 S S3.csv
> Tuples deleted:
> 1
> Command time:
> 2 ms
> COMMIT T6
> Transaction T6 was committed.

9

TURN OVER

---

▷ Rolling back transaction T4 allows transaction T5 to proceed.

> ROLLBACK T4
> Transaction T4 was rolled back.
> RESUME T5
> Resuming transaction T5.
> Tuples added:
> 1
> Command time:
> 2 ms
> QUERY T5 R(X,Y),
> S(Y,Z)
> 1,2,11
> 1,2,12
> 5,6,15
> Number of answers:
> 3
> Command time:
> 1 ms
> COMMIT T5
> Transaction T5 was committed.

▷ At this point, relation R contains tuples (1, 2) and (5,6), and relation S contains tuples (2, 11), (2,12), (4, 14), and (6, 15). This is confirmed by running the query in parallel transactions.

> BEGIN T7
> Transaction T7 was created.
> QUERY T7 R(X,Y), S(Y,Z)
> 1,2,11
> 1,2,12
> 5,6,15
> Number of answers: 3
> Command time:
> 1 ms
> BEGIN T8
> Transaction T8 was created.
> QUERY T8 R(X,Y),
> S(Y,Z)
> 1,2,11
> 1,2,12
> 5,6,15
> Number of answers:
> 3
> Command time:
> 1 ms

▷ Inserting tuple (6,16) into S on T8 would violate serialisability as it would add a phantom row (5, 6, 16) into the query result of T7, so transaction T8 is suspended.

> ADD T8 S S4.csv
> Transaction T8 was suspended.

▷ Inserting tuple (6, 16) into S on T7 would violate serialisability in the same way. The system detects a lock cycle (which in this case involves predicate locks!) and rolls back the younger transaction T8, which allows T7 to proceed without being suspended.

> ADD T7 S S4.csv
> A deadlock was detected, and transaction T8 was rolled back.
> Tuples added:
> 1
> Command time:
> 2 ms
> QUERY T7 R(X,Y), S(Y,Z)
> 1,2,11
> 1,2,12
> 5,6,15
> 5,6,16
> Number of answers: 4
> Command time:
> 1 ms

10

---

▷ The system quits.

> QUIT
> Goodbye!

Appendix B: Developing and Submitting Your Solution

To ensure a timely and fair assessment of your work, you should stick closely to the following instructions.

• Submit your solution as a single zip archive. Using any other format may prevent your solution from being unpacked and assessed. The name of your archive should be nnn.zip, where nnn is your candidate number.
• Your zip archive should contain a single PDF file containing the report. Please make sure that this file contains no metadata that could identify you as the author and thus prevent anonymised assessment of your work.
• Your zip archive should contain a folder called source containing all source code written in C/C++. Use at least C99 or C++11 (i.e., any later version is allowed). Use only the standard libraries provided with these languages: installing third-party libraries will not be feasible during assessment, and solving this assignment does not require any such libraries. Refrain from using platform-specific code.
• Assessment will involve compiling your code and testing its correctness on several examples. It is crucial that your solution can be successfully compiled and run on either departmental lab machines or on macOS Tahoe; it is unlikely that you will pass this exam if your code cannot be compiled and tested. No compilation errors will be corrected during assessment. Indicate in your report what platform you used to develop and test your solution.

To make sure that the code can be compiled easily, please provide a GNU makefile or a Bash script called compile.sh that can perform 'one-click' compilation. Should compilation require any steps beyond just typing make or ./compile.sh, please describe them in your report. A convoluted compilation procedure is likely to make assessment of your work difficult, which can only negatively impact your final mark. If anyhow possible, avoid using CMake as that toolchain often makes compilation unnecessarily complicated.
• Upload your zip archive to Inspera by the time specified on the cover page.

11

LAST PAGE
