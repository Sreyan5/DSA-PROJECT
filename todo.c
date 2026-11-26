#include "todo.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool contains_case_insensitive(const char *haystack, const char *needle) {
    if (!haystack || !needle) {
        return false;
    }
    if (*needle == '\0') {
        return true;
    }

    size_t needle_len = strlen(needle);
    for (const char *p = haystack; *p != '\0'; p++) {
        size_t i = 0;
        while (i < needle_len && p[i] != '\0' &&
               tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == needle_len) {
            return true;
        }
    }
    return false;
}

static void print_table_header(void) {
    printf("+------+----------+----------+--------------+--------------+------------------------------------------+\n");
    printf("|  ID  | Priority | Urgency  | Category     | Deadline     | Title                                    |\n");
    printf("+------+----------+----------+--------------+--------------+------------------------------------------+\n");
}

static void print_table_footer(void) {
    printf("+------+----------+----------+--------------+--------------+------------------------------------------+\n");
}

static void print_task_row(const Task *t) {
    printf("| %-4d | P%-7d | %-8s | %-12.12s | %-12.12s | %-40.40s |\n",
           t->id,
           t->priority,
           pq_priority_label(t->priority),
           t->category,
           t->deadline,
           t->title);
}

void todo_sanitize_field(char *dest, size_t dest_size, const char *src, const char *fallback) {
    if (!dest || dest_size == 0) {
        return;
    }

    if (!src) {
        src = fallback ? fallback : "";
    }

    /* Skip leading whitespace */
    while (*src && isspace((unsigned char)*src)) {
        src++;
    }

    size_t j = 0;
    for (size_t i = 0; src[i] != '\0' && j + 1 < dest_size; i++) {
        char c = src[i];
        if (c == '\r' || c == '\n') {
            continue;
        }
        if (c == '|') {
            c = '/';
        }
        dest[j++] = c;
    }

    /* Trim trailing whitespace */
    while (j > 0 && isspace((unsigned char)dest[j - 1])) {
        j--;
    }
    dest[j] = '\0';

    if (j == 0 && fallback && fallback[0] != '\0') {
        snprintf(dest, dest_size, "%s", fallback);
    }
}

bool todo_init(TodoManager *mgr, const char *filepath) {
    if (!mgr) {
        return false;
    }

    if (!pq_init(&mgr->pq, 16)) {
        return false;
    }

    mgr->next_id = 1;
    mgr->next_seq = 1;
    mgr->completed_count = 0;
    memset(&mgr->last_completed, 0, sizeof(Task));
    mgr->has_last_completed = false;
    mgr->dirty = false;

    const char *path = (filepath && filepath[0] != '\0') ? filepath : DEFAULT_TASKS_FILE;
    snprintf(mgr->filepath, sizeof(mgr->filepath), "%s", path);
    return true;
}

void todo_destroy(TodoManager *mgr) {
    if (!mgr) {
        return;
    }
    pq_destroy(&mgr->pq);
    mgr->next_id = 1;
    mgr->next_seq = 1;
    mgr->completed_count = 0;
    mgr->has_last_completed = false;
    mgr->dirty = false;
}

bool todo_add_task(TodoManager *mgr,
                   const char *title,
                   int priority,
                   const char *category,
                   const char *deadline,
                   int *out_id) {
    if (!mgr || !title) {
        return false;
    }
    if (priority < PRIORITY_MIN || priority > PRIORITY_MAX) {
        return false;
    }

    char clean_title[MAX_TITLE_LEN];
    todo_sanitize_field(clean_title, sizeof(clean_title), title, "");
    if (clean_title[0] == '\0') {
        return false;
    }

    Task task;
    memset(&task, 0, sizeof(Task));
    task.id = mgr->next_id;
    task.priority = priority;
    task.seq = mgr->next_seq;
    snprintf(task.title, sizeof(task.title), "%s", clean_title);
    todo_sanitize_field(task.category, sizeof(task.category), category, "General");
    todo_sanitize_field(task.deadline, sizeof(task.deadline), deadline, "None");

    if (!pq_push(&mgr->pq, &task)) {
        return false;
    }

    if (out_id) {
        *out_id = task.id;
    }
    mgr->next_id++;
    mgr->next_seq++;
    mgr->dirty = true;
    return true;
}

bool todo_peek_urgent(const TodoManager *mgr, Task *out_task) {
    if (!mgr || !out_task) {
        return false;
    }
    return pq_peek(&mgr->pq, out_task);
}

bool todo_complete_urgent(TodoManager *mgr, Task *out_task) {
    if (!mgr) {
        return false;
    }

    Task completed;
    if (!pq_pop(&mgr->pq, &completed)) {
        return false;
    }

    mgr->completed_count++;
    mgr->last_completed = completed;
    mgr->has_last_completed = true;
    mgr->dirty = true;

    if (out_task) {
        *out_task = completed;
    }
    return true;
}

bool todo_undo_last_complete(TodoManager *mgr, Task *out_task) {
    if (!mgr || !mgr->has_last_completed) {
        return false;
    }

    if (!pq_push(&mgr->pq, &mgr->last_completed)) {
        return false;
    }

    if (out_task) {
        *out_task = mgr->last_completed;
    }
    if (mgr->completed_count > 0) {
        mgr->completed_count--;
    }
    mgr->has_last_completed = false;
    mgr->dirty = true;
    return true;
}

bool todo_reprioritize(TodoManager *mgr, int id, int new_priority) {
    if (!mgr) {
        return false;
    }
    if (!pq_update_priority(&mgr->pq, id, new_priority)) {
        return false;
    }
    mgr->dirty = true;
    return true;
}

bool todo_delete_task(TodoManager *mgr, int id, Task *out_task) {
    if (!mgr) {
        return false;
    }
    if (!pq_remove_by_id(&mgr->pq, id, out_task)) {
        return false;
    }
    mgr->dirty = true;
    return true;
}

bool todo_get_task_by_id(const TodoManager *mgr, int id, Task *out_task) {
    if (!mgr || !out_task) {
        return false;
    }
    int idx = pq_find_index_by_id(&mgr->pq, id);
    if (idx < 0) {
        return false;
    }
    *out_task = mgr->pq.data[idx];
    return true;
}

void todo_clear_all(TodoManager *mgr) {
    if (!mgr) {
        return;
    }
    if (!pq_is_empty(&mgr->pq)) {
        mgr->dirty = true;
    }
    pq_clear(&mgr->pq);
    mgr->has_last_completed = false;
}

void todo_print_sorted(const TodoManager *mgr) {
    if (!mgr || pq_is_empty(&mgr->pq)) {
        printf("\n[Info] No pending tasks in the priority queue.\n");
        return;
    }

    size_t n = pq_size(&mgr->pq);
    Task *sorted = (Task *)malloc(n * sizeof(Task));
    if (!sorted) {
        printf("\n[Error] Out of memory while generating sorted task view.\n");
        return;
    }

    size_t count = 0;
    if (!pq_get_sorted_tasks(&mgr->pq, sorted, n, &count)) {
        free(sorted);
        printf("\n[Error] Failed to read tasks from priority queue.\n");
        return;
    }

    printf("\n=== Pending Tasks (Ordered by Highest Urgency First) ===\n");
    print_table_header();
    for (size_t i = 0; i < count; i++) {
        print_task_row(&sorted[i]);
    }
    print_table_footer();
    printf("Total pending: %zu | Heap invariant valid: %s\n",
           count, pq_verify_heap_invariant(&mgr->pq) ? "YES" : "NO");

    free(sorted);
}

void todo_print_heap_tree(const TodoManager *mgr) {
    if (!mgr || pq_is_empty(&mgr->pq)) {
        printf("\n[Info] Priority heap is empty.\n");
        return;
    }

    printf("\n=== Internal Min-Heap Array Structure (Size: %zu, Capacity: %zu) ===\n",
           mgr->pq.size, mgr->pq.capacity);
    printf("%-6s %-6s %-9s %-8s %-8s %-8s %s\n",
           "Index", "ID", "Priority", "Parent", "Left", "Right", "Title");
    printf("--------------------------------------------------------------------------------\n");

    for (size_t i = 0; i < mgr->pq.size; i++) {
        const Task *t = &mgr->pq.data[i];
        int parent = (i == 0) ? -1 : (int)((i - 1) / 2);
        size_t left = 2 * i + 1;
        size_t right = 2 * i + 2;

        char p_buf[32], l_buf[32], r_buf[32];
        if (parent < 0) {
            snprintf(p_buf, sizeof(p_buf), "ROOT");
        } else {
            snprintf(p_buf, sizeof(p_buf), "[%d]", parent);
        }
        if (left < mgr->pq.size) {
            snprintf(l_buf, sizeof(l_buf), "[%zu]", left);
        } else {
            snprintf(l_buf, sizeof(l_buf), "-");
        }
        if (right < mgr->pq.size) {
            snprintf(r_buf, sizeof(r_buf), "[%zu]", right);
        } else {
            snprintf(r_buf, sizeof(r_buf), "-");
        }

        printf("[%-3zu]  %-6d P%-8d %-8s %-8s %-8s %s\n",
               i, t->id, t->priority, p_buf, l_buf, r_buf, t->title);
    }
}

size_t todo_search_tasks(const TodoManager *mgr, const char *keyword) {
    if (!mgr || !keyword || keyword[0] == '\0' || pq_is_empty(&mgr->pq)) {
        printf("\n[Info] No matching tasks found.\n");
        return 0;
    }

    size_t n = pq_size(&mgr->pq);
    Task *sorted = (Task *)malloc(n * sizeof(Task));
    if (!sorted) {
        return 0;
    }

    size_t count = 0;
    if (!pq_get_sorted_tasks(&mgr->pq, sorted, n, &count)) {
        free(sorted);
        return 0;
    }

    size_t matches = 0;
    for (size_t i = 0; i < count; i++) {
        if (contains_case_insensitive(sorted[i].title, keyword) ||
            contains_case_insensitive(sorted[i].category, keyword)) {
            if (matches == 0) {
                printf("\n=== Search Results for \"%s\" ===\n", keyword);
                print_table_header();
            }
            print_task_row(&sorted[i]);
            matches++;
        }
    }

    if (matches > 0) {
        print_table_footer();
        printf("Matches found: %zu\n", matches);
    } else {
        printf("\n[Info] No tasks matched \"%s\".\n", keyword);
    }

    free(sorted);
    return matches;
}

size_t todo_filter_by_priority(const TodoManager *mgr, int priority) {
    if (!mgr || priority < PRIORITY_MIN || priority > PRIORITY_MAX || pq_is_empty(&mgr->pq)) {
        printf("\n[Info] No tasks found at priority P%d.\n", priority);
        return 0;
    }

    size_t n = pq_size(&mgr->pq);
    Task *sorted = (Task *)malloc(n * sizeof(Task));
    if (!sorted) {
        return 0;
    }

    size_t count = 0;
    if (!pq_get_sorted_tasks(&mgr->pq, sorted, n, &count)) {
        free(sorted);
        return 0;
    }

    size_t matches = 0;
    for (size_t i = 0; i < count; i++) {
        if (sorted[i].priority == priority) {
            if (matches == 0) {
                printf("\n=== Tasks with Priority P%d (%s) ===\n",
                       priority, pq_priority_label(priority));
                print_table_header();
            }
            print_task_row(&sorted[i]);
            matches++;
        }
    }

    if (matches > 0) {
        print_table_footer();
        printf("Tasks at P%d: %zu\n", priority, matches);
    } else {
        printf("\n[Info] No tasks found at priority P%d (%s).\n",
               priority, pq_priority_label(priority));
    }

    free(sorted);
    return matches;
}

void todo_print_stats(const TodoManager *mgr) {
    if (!mgr) {
        return;
    }

    size_t counts[PRIORITY_MAX + 1] = {0};
    for (size_t i = 0; i < mgr->pq.size; i++) {
        int p = mgr->pq.data[i].priority;
        if (p >= PRIORITY_MIN && p <= PRIORITY_MAX) {
            counts[p]++;
        }
    }

    printf("\n=== Priority Queue Summary ===\n");
    printf("Pending tasks      : %zu\n", mgr->pq.size);
    printf("Completed (session): %zu\n", mgr->completed_count);
    printf("Heap capacity      : %zu\n", mgr->pq.capacity);
    printf("Unsaved changes    : %s\n", mgr->dirty ? "Yes" : "No");
    printf("Data file          : %s\n", mgr->filepath);
    printf("Breakdown by urgency:\n");
    for (int p = PRIORITY_MIN; p <= PRIORITY_MAX; p++) {
        printf("  P%d (%-8s): %zu\n", p, pq_priority_label(p), counts[p]);
    }
}
