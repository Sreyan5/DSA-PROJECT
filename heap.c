#include "heap.h"

#include <stdlib.h>
#include <string.h>

#define PQ_DEFAULT_CAPACITY 16

/* Returns true if task `a` has strictly higher urgency than task `b`.
 * Lower numeric priority means higher urgency (1 = Critical).
 * On equal priority, smaller sequence number (older task) wins for FIFO stability. */
static bool task_has_higher_urgency(const Task *a, const Task *b) {
    if (a->priority != b->priority) {
        return a->priority < b->priority;
    }
    return a->seq < b->seq;
}

static void swap_tasks(Task *a, Task *b) {
    Task temp = *a;
    *a = *b;
    *b = temp;
}

static bool pq_ensure_capacity(PriorityQueue *pq, size_t min_capacity) {
    if (pq->capacity >= min_capacity) {
        return true;
    }

    size_t new_capacity = (pq->capacity == 0) ? PQ_DEFAULT_CAPACITY : pq->capacity;
    while (new_capacity < min_capacity) {
        if (new_capacity > ((size_t)-1) / 2) {
            return false;
        }
        new_capacity *= 2;
    }

    Task *new_data = (Task *)realloc(pq->data, new_capacity * sizeof(Task));
    if (!new_data) {
        return false;
    }

    pq->data = new_data;
    pq->capacity = new_capacity;
    return true;
}

static void heapify_up(PriorityQueue *pq, size_t index) {
    while (index > 0) {
        size_t parent = (index - 1) / 2;
        if (task_has_higher_urgency(&pq->data[index], &pq->data[parent])) {
            swap_tasks(&pq->data[index], &pq->data[parent]);
            index = parent;
        } else {
            break;
        }
    }
}

static void heapify_down(PriorityQueue *pq, size_t index) {
    while (true) {
        size_t left = 2 * index + 1;
        size_t right = 2 * index + 2;
        size_t best = index;

        if (left < pq->size && task_has_higher_urgency(&pq->data[left], &pq->data[best])) {
            best = left;
        }
        if (right < pq->size && task_has_higher_urgency(&pq->data[right], &pq->data[best])) {
            best = right;
        }

        if (best == index) {
            break;
        }

        swap_tasks(&pq->data[index], &pq->data[best]);
        index = best;
    }
}

bool pq_init(PriorityQueue *pq, size_t initial_capacity) {
    if (!pq) {
        return false;
    }

    size_t cap = (initial_capacity == 0) ? PQ_DEFAULT_CAPACITY : initial_capacity;
    pq->data = (Task *)malloc(cap * sizeof(Task));
    if (!pq->data) {
        pq->size = 0;
        pq->capacity = 0;
        return false;
    }

    pq->size = 0;
    pq->capacity = cap;
    return true;
}

void pq_destroy(PriorityQueue *pq) {
    if (!pq) {
        return;
    }
    free(pq->data);
    pq->data = NULL;
    pq->size = 0;
    pq->capacity = 0;
}

void pq_clear(PriorityQueue *pq) {
    if (!pq) {
        return;
    }
    pq->size = 0;
}

bool pq_is_empty(const PriorityQueue *pq) {
    return !pq || pq->size == 0;
}

size_t pq_size(const PriorityQueue *pq) {
    return pq ? pq->size : 0;
}

bool pq_push(PriorityQueue *pq, const Task *task) {
    if (!pq || !task) {
        return false;
    }
    if (task->priority < PRIORITY_MIN || task->priority > PRIORITY_MAX) {
        return false;
    }
    if (!pq_ensure_capacity(pq, pq->size + 1)) {
        return false;
    }

    pq->data[pq->size] = *task;
    heapify_up(pq, pq->size);
    pq->size++;
    return true;
}

bool pq_peek(const PriorityQueue *pq, Task *out_task) {
    if (!pq || !out_task || pq->size == 0) {
        return false;
    }
    *out_task = pq->data[0];
    return true;
}

bool pq_pop(PriorityQueue *pq, Task *out_task) {
    if (!pq || pq->size == 0) {
        return false;
    }

    if (out_task) {
        *out_task = pq->data[0];
    }

    pq->size--;
    if (pq->size > 0) {
        pq->data[0] = pq->data[pq->size];
        heapify_down(pq, 0);
    }
    return true;
}

int pq_find_index_by_id(const PriorityQueue *pq, int id) {
    if (!pq || id <= 0) {
        return -1;
    }
    for (size_t i = 0; i < pq->size; i++) {
        if (pq->data[i].id == id) {
            return (int)i;
        }
    }
    return -1;
}

bool pq_update_priority(PriorityQueue *pq, int id, int new_priority) {
    if (!pq || new_priority < PRIORITY_MIN || new_priority > PRIORITY_MAX) {
        return false;
    }

    int idx = pq_find_index_by_id(pq, id);
    if (idx < 0) {
        return false;
    }

    int old_priority = pq->data[idx].priority;
    if (old_priority == new_priority) {
        return true;
    }

    pq->data[idx].priority = new_priority;
    if (new_priority < old_priority) {
        heapify_up(pq, (size_t)idx);
    } else {
        heapify_down(pq, (size_t)idx);
    }
    return true;
}

bool pq_remove_by_id(PriorityQueue *pq, int id, Task *out_task) {
    if (!pq || pq->size == 0) {
        return false;
    }

    int idx_signed = pq_find_index_by_id(pq, id);
    if (idx_signed < 0) {
        return false;
    }

    size_t idx = (size_t)idx_signed;
    if (out_task) {
        *out_task = pq->data[idx];
    }

    pq->size--;
    if (idx == pq->size) {
        return true;
    }

    Task replacement = pq->data[pq->size];
    Task removed = pq->data[idx];
    pq->data[idx] = replacement;

    if (task_has_higher_urgency(&replacement, &removed)) {
        heapify_up(pq, idx);
    } else {
        heapify_down(pq, idx);
    }
    return true;
}

bool pq_get_sorted_tasks(const PriorityQueue *pq, Task *out_array, size_t max_count, size_t *out_count) {
    if (!pq || !out_count) {
        return false;
    }

    if (pq->size == 0) {
        *out_count = 0;
        return true;
    }

    if (!out_array || max_count < pq->size) {
        return false;
    }

    PriorityQueue clone;
    if (!pq_init(&clone, pq->size)) {
        return false;
    }

    memcpy(clone.data, pq->data, pq->size * sizeof(Task));
    clone.size = pq->size;

    size_t count = 0;
    while (!pq_is_empty(&clone)) {
        pq_pop(&clone, &out_array[count]);
        count++;
    }

    pq_destroy(&clone);
    *out_count = count;
    return true;
}

bool pq_verify_heap_invariant(const PriorityQueue *pq) {
    if (!pq) {
        return false;
    }
    for (size_t i = 0; i < pq->size; i++) {
        size_t left = 2 * i + 1;
        size_t right = 2 * i + 2;
        if (left < pq->size && task_has_higher_urgency(&pq->data[left], &pq->data[i])) {
            return false;
        }
        if (right < pq->size && task_has_higher_urgency(&pq->data[right], &pq->data[i])) {
            return false;
        }
    }
    return true;
}

const char *pq_priority_label(int priority) {
    switch (priority) {
        case 1: return "CRITICAL";
        case 2: return "HIGH";
        case 3: return "MEDIUM";
        case 4: return "LOW";
        case 5: return "OPTIONAL";
        default: return "UNKNOWN";
    }
}

