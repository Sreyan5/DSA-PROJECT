#ifndef HEAP_H
#define HEAP_H

#include <stdbool.h>
#include <stddef.h>

#define MAX_TITLE_LEN 128
#define MAX_CATEGORY_LEN 32
#define MAX_DEADLINE_LEN 32

#define PRIORITY_MIN 1 /* 1 = Critical / Most Urgent */
#define PRIORITY_MAX 5 /* 5 = Low / Least Urgent */

typedef struct {
    int id;
    int priority;               /* Lower number = higher urgency (1..5) */
    unsigned long long seq;     /* Monotonic sequence for FIFO tie-breaking */
    char title[MAX_TITLE_LEN];
    char category[MAX_CATEGORY_LEN];
    char deadline[MAX_DEADLINE_LEN];
} Task;

typedef struct {
    Task *data;
    size_t size;
    size_t capacity;
} PriorityQueue;

/* Lifecycle */
bool pq_init(PriorityQueue *pq, size_t initial_capacity);
void pq_destroy(PriorityQueue *pq);
void pq_clear(PriorityQueue *pq);

/* Core Priority Queue Operations */
bool pq_is_empty(const PriorityQueue *pq);
size_t pq_size(const PriorityQueue *pq);
bool pq_push(PriorityQueue *pq, const Task *task);
bool pq_peek(const PriorityQueue *pq, Task *out_task);
bool pq_pop(PriorityQueue *pq, Task *out_task);

/* Search, Update, and Removal by Task ID */
int pq_find_index_by_id(const PriorityQueue *pq, int id);
bool pq_update_priority(PriorityQueue *pq, int id, int new_priority);
bool pq_remove_by_id(PriorityQueue *pq, int id, Task *out_task);

/* Non-destructive Sorted Snapshot and Invariant Verification */
bool pq_get_sorted_tasks(const PriorityQueue *pq, Task *out_array, size_t max_count, size_t *out_count);
bool pq_verify_heap_invariant(const PriorityQueue *pq);

/* Utility */
const char *pq_priority_label(int priority);

#endif /* HEAP_H */

