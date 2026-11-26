#ifndef TODO_H
#define TODO_H

#include "heap.h"

#define DEFAULT_TASKS_FILE "tasks.txt"
#define MAX_FILEPATH_LEN 256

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

/* Lifecycle */
bool todo_init(TodoManager *mgr, const char *filepath);
void todo_destroy(TodoManager *mgr);

/* Task Operations */
bool todo_add_task(TodoManager *mgr,
                   const char *title,
                   int priority,
                   const char *category,
                   const char *deadline,
                   int *out_id);
bool todo_peek_urgent(const TodoManager *mgr, Task *out_task);
bool todo_complete_urgent(TodoManager *mgr, Task *out_task);
bool todo_undo_last_complete(TodoManager *mgr, Task *out_task);
bool todo_reprioritize(TodoManager *mgr, int id, int new_priority);
bool todo_delete_task(TodoManager *mgr, int id, Task *out_task);
bool todo_get_task_by_id(const TodoManager *mgr, int id, Task *out_task);
void todo_clear_all(TodoManager *mgr);

/* Display, Search, and Diagnostics */
void todo_print_sorted(const TodoManager *mgr);
void todo_print_heap_tree(const TodoManager *mgr);
size_t todo_search_tasks(const TodoManager *mgr, const char *keyword);
size_t todo_filter_by_priority(const TodoManager *mgr, int priority);
void todo_print_stats(const TodoManager *mgr);

/* String Sanitization Helper */
void todo_sanitize_field(char *dest, size_t dest_size, const char *src, const char *fallback);

#endif /* TODO_H */

