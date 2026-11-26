#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fileio.h"
#include "heap.h"
#include "todo.h"

static int tests_passed = 0;
static int tests_failed = 0;

#define RUN_TEST(fn)                                                    \
    do {                                                                \
        printf("  [RUN ] %s...\n", #fn);                                \
        if (fn()) {                                                     \
            printf("  [PASS] %s\n", #fn);                               \
            tests_passed++;                                             \
        } else {                                                        \
            printf("  [FAIL] %s\n", #fn);                               \
            tests_failed++;                                             \
        }                                                               \
    } while (0)

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            fprintf(stderr, "    Assertion failed at %s:%d: %s\n",      \
                    __FILE__, __LINE__, #cond);                         \
            return false;                                               \
        }                                                               \
    } while (0)

static Task make_task(int id, int priority, unsigned long long seq,
                      const char *title, const char *cat, const char *due) {
    Task t;
    memset(&t, 0, sizeof(Task));
    t.id = id;
    t.priority = priority;
    t.seq = seq;
    snprintf(t.title, sizeof(t.title), "%s", title);
    snprintf(t.category, sizeof(t.category), "%s", cat);
    snprintf(t.deadline, sizeof(t.deadline), "%s", due);
    return t;
}

static bool test_init_and_empty(void) {
    PriorityQueue pq;
    CHECK(pq_init(&pq, 4));
    CHECK(pq_is_empty(&pq));
    CHECK(pq_size(&pq) == 0);
    CHECK(pq_verify_heap_invariant(&pq));

    Task t;
    CHECK(!pq_peek(&pq, &t));
    CHECK(!pq_pop(&pq, &t));
    CHECK(!pq_remove_by_id(&pq, 1, &t));
    CHECK(!pq_update_priority(&pq, 1, 2));

    pq_destroy(&pq);
    return true;
}

static bool test_push_pop_priority_order(void) {
    PriorityQueue pq;
    CHECK(pq_init(&pq, 4));

    int priorities[] = {4, 1, 5, 2, 3};
    for (int i = 0; i < 5; i++) {
        Task t = make_task(i + 1, priorities[i], (unsigned long long)(i + 1),
                           "Task", "Work", "Today");
        CHECK(pq_push(&pq, &t));
        CHECK(pq_verify_heap_invariant(&pq));
    }
    CHECK(pq_size(&pq) == 5);

    Task top;
    CHECK(pq_peek(&pq, &top));
    CHECK(top.priority == 1);
    CHECK(top.id == 2);

    for (int expected_p = 1; expected_p <= 5; expected_p++) {
        Task popped;
        CHECK(pq_pop(&pq, &popped));
        CHECK(popped.priority == expected_p);
        CHECK(pq_verify_heap_invariant(&pq));
    }
    CHECK(pq_is_empty(&pq));

    pq_destroy(&pq);
    return true;
}

static bool test_fifo_tie_breaking(void) {
    PriorityQueue pq;
    CHECK(pq_init(&pq, 8));

    Task a = make_task(10, 2, 1, "First P2", "Work", "None");
    Task b = make_task(20, 2, 2, "Second P2", "Work", "None");
    Task c = make_task(30, 1, 3, "Urgent P1", "Work", "None");
    Task d = make_task(40, 2, 4, "Third P2", "Work", "None");

    CHECK(pq_push(&pq, &a));
    CHECK(pq_push(&pq, &b));
    CHECK(pq_push(&pq, &c));
    CHECK(pq_push(&pq, &d));
    CHECK(pq_verify_heap_invariant(&pq));

    Task out;
    CHECK(pq_pop(&pq, &out) && out.id == 30);
    CHECK(pq_pop(&pq, &out) && out.id == 10);
    CHECK(pq_pop(&pq, &out) && out.id == 20);
    CHECK(pq_pop(&pq, &out) && out.id == 40);

    pq_destroy(&pq);
    return true;
}

static bool test_dynamic_resize(void) {
    PriorityQueue pq;
    CHECK(pq_init(&pq, 2));

    const int N = 60;
    for (int i = 0; i < N; i++) {
        int p = ((N - i) % 5) + 1;
        Task t = make_task(i + 1, p, (unsigned long long)(i + 1),
                           "Stress Task", "Test", "None");
        CHECK(pq_push(&pq, &t));
        CHECK(pq_verify_heap_invariant(&pq));
    }

    CHECK(pq_size(&pq) == (size_t)N);
    CHECK(pq.capacity >= (size_t)N);

    Task prev;
    CHECK(pq_pop(&pq, &prev));
    for (int i = 1; i < N; i++) {
        Task curr;
        CHECK(pq_pop(&pq, &curr));
        CHECK(pq_verify_heap_invariant(&pq));
        if (prev.priority == curr.priority) {
            CHECK(prev.seq < curr.seq);
        } else {
            CHECK(prev.priority < curr.priority);
        }
        prev = curr;
    }
    CHECK(pq_is_empty(&pq));

    pq_destroy(&pq);
    return true;
}

static bool test_update_priority_up_and_down(void) {
    PriorityQueue pq;
    CHECK(pq_init(&pq, 8));

    Task t1 = make_task(1, 1, 1, "Was Critical", "Work", "Today");
    Task t2 = make_task(2, 3, 2, "Medium Task", "Work", "Today");
    Task t3 = make_task(3, 5, 3, "Was Optional", "Work", "Today");
    Task t4 = make_task(4, 2, 4, "High Task", "Work", "Today");

    CHECK(pq_push(&pq, &t1));
    CHECK(pq_push(&pq, &t2));
    CHECK(pq_push(&pq, &t3));
    CHECK(pq_push(&pq, &t4));

    /* Promote Task #3 (P5 -> P1) -> should heapify_up */
    CHECK(pq_update_priority(&pq, 3, 1));
    CHECK(pq_verify_heap_invariant(&pq));

    /* Demote Task #1 (P1 -> P4) -> should heapify_down */
    CHECK(pq_update_priority(&pq, 1, 4));
    CHECK(pq_verify_heap_invariant(&pq));

    Task out;
    CHECK(pq_pop(&pq, &out) && out.id == 3 && out.priority == 1);
    CHECK(pq_pop(&pq, &out) && out.id == 4 && out.priority == 2);
    CHECK(pq_pop(&pq, &out) && out.id == 2 && out.priority == 3);
    CHECK(pq_pop(&pq, &out) && out.id == 1 && out.priority == 4);

    pq_destroy(&pq);
    return true;
}

static bool test_remove_by_id(void) {
    PriorityQueue pq;
    CHECK(pq_init(&pq, 8));

    for (int i = 1; i <= 7; i++) {
        Task t = make_task(i, ((7 - i) % 5) + 1, (unsigned long long)i,
                           "Task", "General", "None");
        CHECK(pq_push(&pq, &t));
    }

    Task removed;
    /* Remove root */
    Task root;
    CHECK(pq_peek(&pq, &root));
    CHECK(pq_remove_by_id(&pq, root.id, &removed));
    CHECK(removed.id == root.id);
    CHECK(pq_verify_heap_invariant(&pq));
    CHECK(pq_find_index_by_id(&pq, root.id) == -1);

    /* Remove middle element */
    int mid_id = pq.data[pq.size / 2].id;
    CHECK(pq_remove_by_id(&pq, mid_id, &removed));
    CHECK(removed.id == mid_id);
    CHECK(pq_verify_heap_invariant(&pq));

    /* Remove last element */
    int last_id = pq.data[pq.size - 1].id;
    CHECK(pq_remove_by_id(&pq, last_id, &removed));
    CHECK(removed.id == last_id);
    CHECK(pq_verify_heap_invariant(&pq));

    /* Removing missing ID fails cleanly */
    CHECK(!pq_remove_by_id(&pq, 9999, &removed));

    pq_destroy(&pq);
    return true;
}

static bool test_sorted_snapshot_nondestructive(void) {
    PriorityQueue pq;
    CHECK(pq_init(&pq, 8));

    int priorities[] = {5, 2, 4, 1, 3};
    for (int i = 0; i < 5; i++) {
        Task t = make_task(i + 1, priorities[i], (unsigned long long)(i + 1),
                           "Item", "Study", "None");
        CHECK(pq_push(&pq, &t));
    }

    Task sorted[5];
    size_t count = 0;
    CHECK(pq_get_sorted_tasks(&pq, sorted, 5, &count));
    CHECK(count == 5);
    for (int i = 0; i < 5; i++) {
        CHECK(sorted[i].priority == i + 1);
    }

    /* Original heap remains intact */
    CHECK(pq_size(&pq) == 5);
    CHECK(pq_verify_heap_invariant(&pq));

    pq_destroy(&pq);
    return true;
}

static bool test_invalid_inputs(void) {
    PriorityQueue pq;
    CHECK(!pq_init(NULL, 4));
    CHECK(pq_init(&pq, 4));

    Task bad_low = make_task(1, 0, 1, "Bad", "Gen", "None");
    Task bad_high = make_task(2, 6, 2, "Bad", "Gen", "None");
    CHECK(!pq_push(&pq, &bad_low));
    CHECK(!pq_push(&pq, &bad_high));
    CHECK(!pq_push(&pq, NULL));
    CHECK(!pq_peek(&pq, NULL));
    CHECK(pq_is_empty(&pq));

    pq_destroy(&pq);
    return true;
}

static bool test_todo_lifecycle_and_undo(void) {
    TodoManager mgr;
    CHECK(todo_init(&mgr, "test_tasks_tmp.txt"));

    int id1 = 0, id2 = 0, id3 = 0;
    CHECK(todo_add_task(&mgr, "Write code", 2, "Work", "2026-11-28", &id1));
    CHECK(todo_add_task(&mgr, "Fix crash", 1, "Work", "2026-11-27", &id2));
    CHECK(todo_add_task(&mgr, "Clean desk", 5, "Personal", "None", &id3));
    CHECK(!todo_add_task(&mgr, "   ", 1, "Work", "None", NULL));

    Task top;
    CHECK(todo_peek_urgent(&mgr, &top));
    CHECK(top.id == id2);

    Task done;
    CHECK(todo_complete_urgent(&mgr, &done));
    CHECK(done.id == id2);
    CHECK(mgr.completed_count == 1);
    CHECK(pq_size(&mgr.pq) == 2);

    /* Next top should be id1 (P2) */
    CHECK(todo_peek_urgent(&mgr, &top));
    CHECK(top.id == id1);

    /* Undo completion -> id2 (P1) returns to root */
    Task restored;
    CHECK(todo_undo_last_complete(&mgr, &restored));
    CHECK(restored.id == id2);
    CHECK(mgr.completed_count == 0);
    CHECK(todo_peek_urgent(&mgr, &top));
    CHECK(top.id == id2);

    /* Second undo fails when history is empty */
    CHECK(!todo_undo_last_complete(&mgr, &restored));

    todo_destroy(&mgr);
    return true;
}

static bool test_search_filter_and_sanitization(void) {
    TodoManager mgr;
    CHECK(todo_init(&mgr, "test_tasks_tmp.txt"));

    int id1 = 0;
    CHECK(todo_add_task(&mgr, "  Build|Test Heap  ", 1, "Algo|DSA", "2026-11-27", &id1));
    CHECK(todo_add_task(&mgr, "Review notes", 3, "Study", "2026-11-29", NULL));
    CHECK(todo_add_task(&mgr, "Submit report", 1, "Work", "2026-11-28", NULL));

    Task t;
    CHECK(todo_get_task_by_id(&mgr, id1, &t));
    CHECK(strchr(t.title, '|') == NULL);
    CHECK(strcmp(t.title, "Build/Test Heap") == 0);
    CHECK(strcmp(t.category, "Algo/DSA") == 0);

    CHECK(todo_search_tasks(&mgr, "heap") == 1);
    CHECK(todo_search_tasks(&mgr, "WORK") == 1);
    CHECK(todo_search_tasks(&mgr, "nonexistent") == 0);

    CHECK(todo_filter_by_priority(&mgr, 1) == 2);
    CHECK(todo_filter_by_priority(&mgr, 3) == 1);
    CHECK(todo_filter_by_priority(&mgr, 4) == 0);

    todo_destroy(&mgr);
    return true;
}

static bool test_fileio_roundtrip(void) {
    const char *tmp_file = "test_tasks_roundtrip.txt";

    TodoManager mgr;
    CHECK(todo_init(&mgr, tmp_file));

    CHECK(todo_add_task(&mgr, "Database backup", 3, "Ops", "2026-12-01", NULL));
    CHECK(todo_add_task(&mgr, "Patch security bug", 1, "Security", "2026-11-27", NULL));
    CHECK(todo_add_task(&mgr, "Write unit tests", 2, "QA", "2026-11-28", NULL));
    CHECK(todo_add_task(&mgr, "Deploy staging", 2, "Ops", "2026-11-29", NULL));

    CHECK(fileio_save(&mgr, tmp_file));
    CHECK(!mgr.dirty);
    todo_destroy(&mgr);

    TodoManager loaded;
    CHECK(todo_init(&loaded, tmp_file));
    CHECK(fileio_load(&loaded, tmp_file));
    CHECK(pq_size(&loaded.pq) == 4);
    CHECK(pq_verify_heap_invariant(&loaded.pq));
    CHECK(loaded.next_id == 5);
    CHECK(loaded.next_seq == 5);

    Task out;
    CHECK(todo_complete_urgent(&loaded, &out));
    CHECK(out.priority == 1 && strcmp(out.title, "Patch security bug") == 0);

    CHECK(todo_complete_urgent(&loaded, &out));
    CHECK(out.priority == 2 && strcmp(out.title, "Write unit tests") == 0);

    CHECK(todo_complete_urgent(&loaded, &out));
    CHECK(out.priority == 2 && strcmp(out.title, "Deploy staging") == 0);

    CHECK(todo_complete_urgent(&loaded, &out));
    CHECK(out.priority == 3 && strcmp(out.title, "Database backup") == 0);

    todo_destroy(&loaded);
    remove(tmp_file);
    return true;
}

int main(void) {
    printf("================================================================\n");
    printf("    PRIORITY TO-DO LIST (MIN-HEAP) - AUTOMATED TEST SUITE       \n");
    printf("================================================================\n");

    RUN_TEST(test_init_and_empty);
    RUN_TEST(test_push_pop_priority_order);
    RUN_TEST(test_fifo_tie_breaking);
    RUN_TEST(test_dynamic_resize);
    RUN_TEST(test_update_priority_up_and_down);
    RUN_TEST(test_remove_by_id);
    RUN_TEST(test_sorted_snapshot_nondestructive);
    RUN_TEST(test_invalid_inputs);
    RUN_TEST(test_todo_lifecycle_and_undo);
    RUN_TEST(test_search_filter_and_sanitization);
    RUN_TEST(test_fileio_roundtrip);

    printf("----------------------------------------------------------------\n");
    printf("Summary: %d passed, %d failed\n", tests_passed, tests_failed);
    printf("================================================================\n");

    return (tests_failed == 0) ? 0 : 1;
}

