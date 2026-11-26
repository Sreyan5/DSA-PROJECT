# Priority To-Do List Manager (Binary Min-Heap Priority Queue in C)

A modular C implementation of a **Priority-Based To-Do List Manager** powered by an **array-backed Binary Min-Heap (Priority Queue)** so that the most urgent task is always positioned at the root and extracted first in $O(\log n)$ time, with deterministic FIFO tie-breaking and persistent file storage.

---

## Table of Contents

1. [Project Overview](#1-project-overview)
2. [Problem Statement](#2-problem-statement)
3. [DSA Concepts & Why a Priority Queue (Heap) is Used](#3-dsa-concepts--why-a-priority-queue-heap-is-used)
4. [Min-Heap Principle in Priority Task Scheduling](#4-min-heap-principle-in-priority-task-scheduling)
5. [Array-Backed Binary Heap Architecture](#5-array-backed-binary-heap-architecture)
6. [Data Structures and Memory Model](#6-data-structures-and-memory-model)
7. [System Architecture](#7-system-architecture)
8. [Main Menu and User Interface](#8-main-menu-and-user-interface)
9. [Interactive Features Guide](#9-interactive-features-guide)
10. [Sample User Session](#10-sample-user-session)
11. [Algorithms and Pseudocode](#11-algorithms-and-pseudocode)
12. [Time and Space Complexity Analysis](#12-time-and-space-complexity-analysis)
13. [Reliability and Memory Safety Improvements](#13-reliability-and-memory-safety-improvements)
14. [Canonical Project Structure](#14-canonical-project-structure)
15. [Compilation and Execution Instructions](#15-compilation-and-execution-instructions)
16. [Automated Testing Suite](#16-automated-testing-suite)
17. [Known Limitations and Future DSA Enhancements](#17-known-limitations-and-future-dsa-enhancements)

---

## 1. Project Overview

The **Priority To-Do List Manager** is a command-line task management application written in C11. Instead of processing tasks strictly in arrival order (FIFO) or scanning an entire list on every operation, the application maintains pending tasks inside a dynamically resizing **Binary Min-Heap (`PriorityQueue`)**.

Each task is assigned an urgency level from **P1 (`CRITICAL`)** to **P5 (`OPTIONAL`)**:
- **Lower priority number = higher urgency** (`P1` is the most urgent).
- The most urgent task always sits at index `0` of the heap array (`pq->data[0]`), enabling **$O(1)$ peek** and **$O(\log n)$ extraction**.
- Tasks sharing the same priority level are ordered deterministically using a monotonic insertion sequence number (`seq`) so earlier tasks execute first (**FIFO stability**).
- Tasks can be persisted to and reloaded from `tasks.txt` across sessions.

---

## 2. Problem Statement

In real-world workflows—such as incident triage, academic deadlines, and personal task planners—tasks do not arrive in order of importance. A standard list or FIFO queue fails when an urgent `P1` task arrives behind ten `P4` tasks:

- **Unsorted Array / Linked List:** Insertion is $O(1)$, but finding and removing the most urgent task requires an $O(n)$ linear scan.
- **Sorted Array:** Finding the top task is $O(1)$, but inserting a new urgent task requires shifting elements in $O(n)$ time.
- **Standard FIFO Queue:** Processes tasks strictly by arrival time, ignoring urgency.

**Objective:** Design and implement a clean, memory-safe To-Do List system in C using a **Binary Min-Heap Priority Queue** that supports fast insertion, immediate access to the most urgent task, dynamic reprioritization, arbitrary task removal, sorted display, internal heap inspection, and file persistence.

---

## 3. DSA Concepts & Why a Priority Queue (Heap) is Used

A **Priority Queue** is an Abstract Data Type (ADT) where each element has an associated priority and the highest-urgency element is always served first. While a Priority Queue can theoretically be implemented with arrays or linked lists, a **Binary Heap** provides the best practical balance:

| Implementation | Insert (`push`) | Peek Top (`peek`) | Extract Top (`pop`) | Space Overhead |
| :--- | :--- | :--- | :--- | :--- |
| Unsorted Array | $O(1)$ amortized | $O(n)$ | $O(n)$ | Contiguous array |
| Sorted Array | $O(n)$ | $O(1)$ | $O(1)$ (if min at end) / $O(n)$ | Contiguous array |
| Sorted Linked List | $O(n)$ | $O(1)$ | $O(1)$ | Extra `next` pointer per node |
| **Binary Min-Heap (Used)** | **$O(\log n)$** | **$O(1)$** | **$O(\log n)$** | **Contiguous array, zero pointer overhead** |

Key reasons a Binary Heap is ideal here:
1. **Guaranteed Top Access:** The minimum-priority (most urgent) task is always at the root (`index 0`).
2. **Logarithmic Rebalancing:** Both `heapify_up` and `heapify_down` travel at most the height of a complete binary tree ($\lfloor \log_2 n \rfloor$).
3. **Cache-Friendly Storage:** Stored in a contiguous dynamic `Task *data` array without per-node `malloc` calls or child pointers.

---

## 4. Min-Heap Principle in Priority Task Scheduling

In this system, urgency is modeled on a 1–5 scale where **1 represents maximum urgency**:

```text
Priority 1 : CRITICAL  (Most urgent — always served first)
Priority 2 : HIGH
Priority 3 : MEDIUM
Priority 4 : LOW
Priority 5 : OPTIONAL  (Least urgent)
```

### Heap Order Property
For every valid node at index $i$ with parent at $\lfloor (i - 1) / 2 \rfloor$:

$$\text{urgency}(\text{parent}) \ge \text{urgency}(\text{child})$$

Equivalently, using numeric priority keys $(p, \text{seq})$:
- A task $A$ comes before task $B$ (`task_has_higher_urgency(A, B) == true`) iff:
  1. $A.\text{priority} < B.\text{priority}$, **or**
  2. $A.\text{priority} == B.\text{priority}$ and $A.\text{seq} < B.\text{seq}$.

This composite comparator guarantees that **the most urgent task always surfaces to the root**, and equal-priority tasks preserve **FIFO fairness**.

---

## 5. Array-Backed Binary Heap Architecture

Because a Binary Heap is a **complete binary tree**, it maps directly onto a zero-indexed dynamic array without storing `left` or `right` pointers:

- **Root:** `index = 0`
- **Parent of `i` ($i > 0$):** `(i - 1) / 2`
- **Left Child of `i`:** `2 * i + 1`
- **Right Child of `i`:** `2 * i + 2`

### Visual Example
```text
Logical Complete Binary Tree:

                 [0] P1: Fix memory leak
                /                       \
      [1] P2: Submit report       [2] P3: Revise heapify
         /              \
  [3] P4: Backup    [4] P5: Fibonacci notes

Contiguous Heap Array in Memory:
Index: |   0   |   1   |   2   |   3   |   4   |
Value: |  P1   |  P2   |  P3   |  P4   |  P5   |
```

When `pq_pop` removes `[0]`, the last element `[4]` moves temporarily to `[0]` and sinks via `heapify_down` until the Min-Heap invariant is restored.

---

## 6. Data Structures and Memory Model

### `Task` Struct (`heap.h`)
```c
typedef struct {
    int id;                             /* Unique task identifier */
    int priority;                       /* 1 (CRITICAL) .. 5 (OPTIONAL) */
    unsigned long long seq;             /* Monotonic sequence for FIFO tie-break */
    char title[MAX_TITLE_LEN];          /* Task description (128 bytes) */
    char category[MAX_CATEGORY_LEN];    /* Category tag (32 bytes) */
    char deadline[MAX_DEADLINE_LEN];    /* Deadline string (32 bytes) */
} Task;
```

### `PriorityQueue` Struct (`heap.h`)
```c
typedef struct {
    Task *data;        /* Dynamically allocated heap array */
    size_t size;       /* Active number of tasks in heap */
    size_t capacity;   /* Allocated slots; doubles on growth */
} PriorityQueue;
```

### `TodoManager` Struct (`todo.h`)
```c
typedef struct {
    PriorityQueue pq;
    int next_id;
    unsigned long long next_seq;
    size_t completed_count;
    Task last_completed;
    bool has_last_completed;
    bool dirty;
    char filepath[MAX_FILEPATH_LEN];
} TodoManager;
```

### Memory Ownership
- `pq_init` allocates `capacity * sizeof(Task)` on the heap; `pq_ensure_capacity` doubles capacity via `realloc` safely without leaking on allocation failure.
- `pq_destroy` (called by `todo_destroy`) releases `pq->data` and resets metadata pointers/sizes cleanly.
- `pq_get_sorted_tasks` creates a temporary clone of the heap, extracts elements in sorted order, and destroys the clone immediately so the live queue is never mutated during display.

---

## 7. System Architecture

The codebase is separated into four focused modules:

```text
+---------------------------------------------------------------+
|                        main.c (CLI UI)                        |
|   Menu loop, safe fgets/strtol input parsing, user commands   |
+-------------------------------+-------------------------------+
                                |
                                v
+---------------------------------------------------------------+
|                   todo.c / todo.h (Manager)                   |
|  Task lifecycle, ID/seq generation, undo-complete, search,    |
|  priority filter, sorted view, heap tree view, stats          |
+---------------+-------------------------------+---------------+
                |                               |
                v                               v
+-------------------------------+   +---------------------------+
|      heap.c / heap.h          |   |   fileio.c / fileio.h     |
|  Binary Min-Heap ADT:         |   |  Pipe-delimited storage   |
|  push, pop, peek, update,     |   |  load/save to tasks.txt   |
|  remove, verify invariant     |   |  with field validation    |
+-------------------------------+   +---------------------------+
```

---

## 8. Main Menu and User Interface

On startup, `main.c` automatically loads `tasks.txt` (or a custom file passed via `argv[1]`) and displays the live status bar showing the current root task (`O(1)` peek), pending count, completed count, and unsaved status:

```text
----------------------------------------------------------------
 Next Urgent [O(1)]: #1 | P1 (CRITICAL) | Fix memory leak in DSA mini-project before viva
 Pending: 5 | Completed: 0 | Unsaved: No
----------------------------------------------------------------
  1. Add New Task
  2. Peek Most Urgent Task
  3. Complete Most Urgent Task (Extract-Min)
  4. Undo Last Completed Task
  5. View All Tasks (Sorted by Urgency)
  6. Inspect Internal Min-Heap Array Tree
  7. Update / Reprioritize Task by ID
  8. Delete Task by ID
  9. Search Tasks by Keyword
 10. Filter Tasks by Priority Level
 11. View Queue Statistics
 12. Save Tasks to File (tasks.txt)
 13. Reload Tasks from File (tasks.txt)
 14. Clear All Tasks
  0. Exit
----------------------------------------------------------------
```

---

## 9. Interactive Features Guide

- **Add New Task (`1`):** Prompts for title, priority (`1`–`5`), category (default `General`), and deadline (default `None`), then inserts into the heap with `heapify_up`.
- **Peek Most Urgent Task (`2`):** Displays the root element `heap[0]` in $O(1)$ time without removing it.
- **Complete Most Urgent Task (`3`):** Extracts `heap[0]` (`pq_pop`), rebalances via `heapify_down`, increments `completed_count`, and stores the task in `last_completed`.
- **Undo Last Completed Task (`4`):** Pushes `last_completed` back into the heap with its original priority and `seq` number so it returns to its exact urgency rank.
- **View All Tasks (`5`):** Clones the heap and pops in priority order to print a formatted table without altering the live queue.
- **Inspect Internal Min-Heap Array Tree (`6`):** Displays every array index `[i]`, its Task ID, priority, parent index, left/right child indices, and title—ideal for verifying the heap invariant during DSA demonstrations.
- **Update / Reprioritize Task (`7`):** Changes a task's priority and selectively invokes `heapify_up` (if urgency increased) or `heapify_down` (if urgency decreased).
- **Delete Task by ID (`8`):** Locates a task by ID, replaces it with the last heap element, and restores the heap invariant in $O(\log n)$.
- **Search & Filter (`9`, `10`):** Case-insensitive keyword search over title/category and filtering by priority level (`P1`–`P5`), displayed in urgency order.
- **Queue Statistics (`11`):** Shows pending count, session completions, allocated heap capacity, dirty flag, and task breakdown across `P1`–`P5`.
- **File Persistence (`12`, `13`):** Saves tasks in priority order to `tasks.txt` (`id|priority|seq|category|deadline|title`) and reloads them safely while advancing `next_id` and `next_seq`.

---

## 10. Sample User Session

```text
================================================================
      PRIORITY TO-DO LIST MANAGER (BINARY MIN-HEAP EDITION)
================================================================
[Loaded] 5 task(s) loaded from "tasks.txt".

Select an option: 1
Enter task title: Prepare viva slides
Priority Scale: 1=CRITICAL, 2=HIGH, 3=MEDIUM, 4=LOW, 5=OPTIONAL
Enter priority (1-5): 1
Enter category [default: General]: Academic
Enter deadline (e.g. 2026-12-01) [default: None]: 2026-11-27
[OK] Task #6 added with priority P1 (CRITICAL).

Select an option: 3
[Completed] Task #1 "Fix memory leak in DSA mini-project before viva" [P1 - CRITICAL] removed from top of heap.

Select an option: 2

=== Most Urgent Task (Heap Root) ===
  ID       : #6
  Title    : Prepare viva slides
  Priority : P1 (CRITICAL)
  Category : Academic
  Deadline : 2026-11-27
```

---

## 11. Algorithms and Pseudocode

### 1. Insert (`pq_push` + `heapify_up`)
```text
function PQ_PUSH(heap, task):
    ensure_capacity(heap, heap.size + 1)
    heap.data[heap.size] = task
    heapify_up(heap, heap.size)
    heap.size = heap.size + 1

function HEAPIFY_UP(heap, index):
    while index > 0:
        parent = (index - 1) / 2
        if HAS_HIGHER_URGENCY(heap.data[index], heap.data[parent]):
            swap(heap.data[index], heap.data[parent])
            index = parent
        else:
            break
```

### 2. Extract Most Urgent (`pq_pop` + `heapify_down`)
```text
function PQ_POP(heap):
    if heap.size == 0:
        return EMPTY
    top = heap.data[0]
    heap.size = heap.size - 1
    if heap.size > 0:
        heap.data[0] = heap.data[heap.size]
        heapify_down(heap, 0)
    return top

function HEAPIFY_DOWN(heap, index):
    loop:
        left = 2 * index + 1
        right = 2 * index + 2
        best = index
        if left < heap.size and HAS_HIGHER_URGENCY(heap.data[left], heap.data[best]):
            best = left
        if right < heap.size and HAS_HIGHER_URGENCY(heap.data[right], heap.data[best]):
            best = right
        if best == index:
            break
        swap(heap.data[index], heap.data[best])
        index = best
```

### 3. Dynamic Reprioritize (`pq_update_priority`)
```text
function PQ_UPDATE_PRIORITY(heap, id, new_priority):
    idx = find_index_by_id(heap, id)          // O(n) lookup
    if idx < 0: return false
    old_priority = heap.data[idx].priority
    heap.data[idx].priority = new_priority
    if new_priority < old_priority:
        heapify_up(heap, idx)                 // O(log n)
    else if new_priority > old_priority:
        heapify_down(heap, idx)               // O(log n)
    return true
```

---

## 12. Time and Space Complexity Analysis

Let $n$ be the number of pending tasks in the priority queue:

| Operation | Function | Time Complexity | Space Complexity | Notes |
| :--- | :--- | :--- | :--- | :--- |
| Peek Most Urgent | `pq_peek` | $O(1)$ | $O(1)$ | Direct read of `data[0]` |
| Add Task | `pq_push` | $O(\log n)$ amortized | $O(1)$ amortized | Dynamic array doubling on full capacity |
| Complete Most Urgent | `pq_pop` | $O(\log n)$ | $O(1)$ | Root swap + `heapify_down` |
| Undo Last Complete | `todo_undo_last_complete` | $O(\log n)$ | $O(1)$ | Re-inserts `last_completed` via `pq_push` |
| Reprioritize by ID | `pq_update_priority` | $O(n)$ | $O(1)$ | $O(n)$ ID scan + $O(\log n)$ sift |
| Delete by ID | `pq_remove_by_id` | $O(n)$ | $O(1)$ | $O(n)$ ID scan + $O(\log n)$ sift |
| Sorted Display | `todo_print_sorted` | $O(n \log n)$ | $O(n)$ | Non-destructive heap clone + $n$ pops |
| Inspect Heap Tree | `todo_print_heap_tree` | $O(n)$ | $O(1)$ | Single linear pass over `data[0..n-1]` |
| Search / Filter | `todo_search_tasks` | $O(n \log n)$ | $O(n)$ | Presents matched tasks in urgency order |
| Save / Load File | `fileio_save` / `fileio_load` | $O(n \log n)$ | $O(n)$ | Persists tasks cleanly in urgency order |

Overall memory usage is **$O(n)$** for storing $n$ `Task` structures in a single contiguous heap buffer.

---

## 13. Reliability and Memory Safety Improvements

1. **Zero `scanf` Input Pitfalls:** All interactive CLI inputs use `fgets` followed by strict `strtol` validation, eliminating leftover newline/buffer corruption and infinite loops on malformed input or `EOF`.
2. **Delimiter Sanitization:** `todo_sanitize_field` strips `\r`/`\n`, trims surrounding whitespace, and converts `|` to `/` so user input can never corrupt the pipe-delimited `tasks.txt` schema.
3. **Overflow-Safe Capacity Doubling:** `pq_ensure_capacity` checks for `size_t` multiplication overflow and preserves the existing buffer if `realloc` returns `NULL`.
4. **Atomic File Reloading:** `fileio_load` constructs and validates a fresh `PriorityQueue` first; only after parsing succeeds does it swap out the active queue, avoiding partial state corruption on I/O failure.
5. **Heap Invariant Verifier:** `pq_verify_heap_invariant` explicitly validates every parent-child pair and is asserted after every mutating operation in the automated test suite.
6. **Exit Guard:** Prompting before exit when `mgr.dirty == true` prevents accidental loss of unsaved changes.

---

## 14. Canonical Project Structure

```text
.
├── .gitignore       # Ignores compiled binaries, object files, and temp test files
├── README.md        # Complete project & DSA documentation
├── tasks.txt        # Sample persisted task list loaded on startup
├── heap.h           # PriorityQueue (Binary Min-Heap) & Task definitions
├── heap.c           # Min-heap operations: push, pop, peek, update, remove, verify
├── todo.h           # TodoManager controller interface
├── todo.c           # Task management, undo, search, filter, sorted & tree views
├── fileio.h         # File persistence interface
├── fileio.c         # Safe serialization & deserialization of tasks.txt
├── main.c           # Interactive CLI menu & user input handlers
└── test_suite.c     # Automated unit & integration test suite
```

---

## 15. Compilation and Execution Instructions

### Prerequisites
- A C11-compatible compiler (`gcc` or `clang`).

### Compile the Main Application
**Windows (PowerShell / MinGW / MSYS2):**
```powershell
gcc -std=c11 -Wall -Wextra -pedantic main.c todo.c heap.c fileio.c -o todo_app.exe
.\todo_app.exe
```

**Linux / macOS:**
```bash
gcc -std=c11 -Wall -Wextra -pedantic main.c todo.c heap.c fileio.c -o todo_app
./todo_app
```

You can also pass a custom task file path as an argument:
```bash
./todo_app my_tasks.txt
```

---

## 16. Automated Testing Suite

Compile and run `test_suite.c` to verify all Min-Heap invariants, tie-breaking rules, reprioritization, arbitrary deletion, search/filtering, undo-complete, and file I/O persistence:

**Windows:**
```powershell
gcc -std=c11 -Wall -Wextra -pedantic test_suite.c todo.c heap.c fileio.c -o test_suite.exe
.\test_suite.exe
```

**Linux / macOS:**
```bash
gcc -std=c11 -Wall -Wextra -pedantic test_suite.c todo.c heap.c fileio.c -o test_suite
./test_suite
```

### Test Cases Covered
1. `test_init_and_empty` — Initialization, empty queue boundary checks.
2. `test_push_pop_priority_order` — Scrambled priority insertions extracted strictly `P1` to `P5`.
3. `test_fifo_tie_breaking` — Equal-priority tasks extracted in insertion sequence order.
4. `test_dynamic_resize` — 60-element stress test verifying dynamic doubling and heap invariants.
5. `test_update_priority_up_and_down` — Promotion (`heapify_up`) and demotion (`heapify_down`).
6. `test_remove_by_id` — Root, interior, leaf, and missing-ID deletion checks.
7. `test_sorted_snapshot_nondestructive` — Non-destructive sorted view leaves live heap unchanged.
8. `test_invalid_inputs` — `NULL` pointer and out-of-range priority (`0`, `6`) rejection.
9. `test_todo_lifecycle_and_undo` — Add, peek, complete, and undo-last-complete flow.
10. `test_search_filter_and_sanitization` — Case-insensitive search, priority filter, and `|` sanitization.
11. `test_fileio_roundtrip` — Save and reload round-trip preserving order, IDs, and sequence numbers.

---

## 17. Known Limitations and Future DSA Enhancements

### Current Limitations
- **ID-Based Lookup Time:** `pq_update_priority` and `pq_remove_by_id` perform an $O(n)$ linear scan to locate the task index before performing the $O(\log n)$ heap sift.
- **Single-Level Undo:** Only the most recently completed task is stored for one-step undo (`last_completed`), rather than a full completed-task history stack.
- **Static Text Deadlines:** Deadlines are stored as informational text strings rather than parsed timestamps used in urgency comparisons.

### Future DSA Enhancements
- **Indexed Priority Queue (Hash Table + Binary Heap):** Maintain an auxiliary `id -> heap_index` hash map so `update_priority` and `remove_by_id` run in **$O(\log n)$ worst-case / expected time**.
- **Undo/History Stack:** Pair the Min-Heap with a LIFO Stack (`history_stack`) for multi-step undo of completed or deleted tasks.
- **d-ary Heap or Fibonacci Heap:** Experiment with a 4-ary heap for improved cache locality or a Fibonacci heap for $O(1)$ amortized priority decreases in large-scale schedulers.
- **Deadline-Aware Composite Comparator:** Parse ISO-8601 dates (`YYYY-MM-DD`) as a secondary urgency key between `priority` and `seq`.

