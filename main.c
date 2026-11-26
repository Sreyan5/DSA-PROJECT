#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fileio.h"
#include "heap.h"
#include "todo.h"

#define INPUT_BUF_SIZE 256

static void trim_newline(char *s) {
    if (!s) {
        return;
    }
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[--len] = '\0';
    }
}

static bool read_line(const char *prompt, char *buf, size_t size) {
    if (prompt) {
        printf("%s", prompt);
        fflush(stdout);
    }
    if (!fgets(buf, (int)size, stdin)) {
        return false;
    }
    trim_newline(buf);
    return true;
}

static bool read_int(const char *prompt, int *out_val) {
    char buf[INPUT_BUF_SIZE];
    if (!read_line(prompt, buf, sizeof(buf))) {
        return false;
    }

    char *p = buf;
    while (*p && isspace((unsigned char)*p)) {
        p++;
    }
    if (*p == '\0') {
        return false;
    }

    char *endptr = NULL;
    long val = strtol(p, &endptr, 10);
    while (*endptr && isspace((unsigned char)*endptr)) {
        endptr++;
    }
    if (*endptr != '\0') {
        return false;
    }

    *out_val = (int)val;
    return true;
}

static void print_banner(void) {
    printf("================================================================\n");
    printf("      PRIORITY TO-DO LIST MANAGER (BINARY MIN-HEAP EDITION)     \n");
    printf("================================================================\n");
}

static void print_menu(const TodoManager *mgr) {
    Task top;
    printf("\n----------------------------------------------------------------\n");
    if (todo_peek_urgent(mgr, &top)) {
        printf(" Next Urgent [O(1)]: #%d | P%d (%s) | %s\n",
               top.id, top.priority, pq_priority_label(top.priority), top.title);
    } else {
        printf(" Next Urgent [O(1)]: <Queue Empty>\n");
    }
    printf(" Pending: %zu | Completed: %zu | Unsaved: %s\n",
           pq_size(&mgr->pq), mgr->completed_count, mgr->dirty ? "Yes" : "No");
    printf("----------------------------------------------------------------\n");
    printf("  1. Add New Task\n");
    printf("  2. Peek Most Urgent Task\n");
    printf("  3. Complete Most Urgent Task (Extract-Min)\n");
    printf("  4. Undo Last Completed Task\n");
    printf("  5. View All Tasks (Sorted by Urgency)\n");
    printf("  6. Inspect Internal Min-Heap Array Tree\n");
    printf("  7. Update / Reprioritize Task by ID\n");
    printf("  8. Delete Task by ID\n");
    printf("  9. Search Tasks by Keyword\n");
    printf(" 10. Filter Tasks by Priority Level\n");
    printf(" 11. View Queue Statistics\n");
    printf(" 12. Save Tasks to File (%s)\n", mgr->filepath);
    printf(" 13. Reload Tasks from File (%s)\n", mgr->filepath);
    printf(" 14. Clear All Tasks\n");
    printf("  0. Exit\n");
    printf("----------------------------------------------------------------\n");
}

static void handle_add_task(TodoManager *mgr) {
    char title[MAX_TITLE_LEN];
    char category[MAX_CATEGORY_LEN];
    char deadline[MAX_DEADLINE_LEN];
    int priority = 0;

    if (!read_line("Enter task title: ", title, sizeof(title))) {
        return;
    }

    printf("Priority Scale: 1=CRITICAL, 2=HIGH, 3=MEDIUM, 4=LOW, 5=OPTIONAL\n");
    if (!read_int("Enter priority (1-5): ", &priority) ||
        priority < PRIORITY_MIN || priority > PRIORITY_MAX) {
        printf("[Error] Invalid priority. Please enter an integer from 1 to 5.\n");
        return;
    }

    if (!read_line("Enter category [default: General]: ", category, sizeof(category))) {
        return;
    }
    if (!read_line("Enter deadline (e.g. 2026-12-01) [default: None]: ", deadline, sizeof(deadline))) {
        return;
    }

    int new_id = 0;
    if (todo_add_task(mgr, title, priority, category, deadline, &new_id)) {
        printf("[OK] Task #%d added with priority P%d (%s).\n",
               new_id, priority, pq_priority_label(priority));
    } else {
        printf("[Error] Failed to add task (title cannot be empty).\n");
    }
}

static void handle_peek_urgent(const TodoManager *mgr) {
    Task top;
    if (!todo_peek_urgent(mgr, &top)) {
        printf("[Info] The priority queue is empty.\n");
        return;
    }

    printf("\n=== Most Urgent Task (Heap Root) ===\n");
    printf("  ID       : #%d\n", top.id);
    printf("  Title    : %s\n", top.title);
    printf("  Priority : P%d (%s)\n", top.priority, pq_priority_label(top.priority));
    printf("  Category : %s\n", top.category);
    printf("  Deadline : %s\n", top.deadline);
}

static void handle_complete_urgent(TodoManager *mgr) {
    Task done;
    if (!todo_complete_urgent(mgr, &done)) {
        printf("[Info] No pending tasks to complete.\n");
        return;
    }

    printf("[Completed] Task #%d \"%s\" [P%d - %s] removed from top of heap.\n",
           done.id, done.title, done.priority, pq_priority_label(done.priority));
}

static void handle_undo_complete(TodoManager *mgr) {
    Task restored;
    if (!todo_undo_last_complete(mgr, &restored)) {
        printf("[Info] No recently completed task available to undo.\n");
        return;
    }

    printf("[Restored] Task #%d \"%s\" [P%d - %s] pushed back into heap.\n",
           restored.id, restored.title, restored.priority, pq_priority_label(restored.priority));
}

static void handle_reprioritize(TodoManager *mgr) {
    int id = 0;
    int new_p = 0;

    if (!read_int("Enter Task ID to update: ", &id)) {
        printf("[Error] Invalid Task ID.\n");
        return;
    }

    Task existing;
    if (!todo_get_task_by_id(mgr, id, &existing)) {
        printf("[Error] Task #%d not found.\n", id);
        return;
    }

    printf("Current task: \"%s\" [P%d - %s]\n",
           existing.title, existing.priority, pq_priority_label(existing.priority));
    if (!read_int("Enter new priority (1-5): ", &new_p) ||
        new_p < PRIORITY_MIN || new_p > PRIORITY_MAX) {
        printf("[Error] Invalid priority. Must be between 1 and 5.\n");
        return;
    }

    if (todo_reprioritize(mgr, id, new_p)) {
        printf("[OK] Task #%d updated to P%d (%s) and heap rebalanced.\n",
               id, new_p, pq_priority_label(new_p));
    } else {
        printf("[Error] Could not update task #%d.\n", id);
    }
}

static void handle_delete_task(TodoManager *mgr) {
    int id = 0;
    if (!read_int("Enter Task ID to delete: ", &id)) {
        printf("[Error] Invalid Task ID.\n");
        return;
    }

    Task removed;
    if (todo_delete_task(mgr, id, &removed)) {
        printf("[Deleted] Task #%d \"%s\" [P%d] removed.\n",
               removed.id, removed.title, removed.priority);
    } else {
        printf("[Error] Task #%d not found.\n", id);
    }
}

static void handle_search(const TodoManager *mgr) {
    char keyword[MAX_TITLE_LEN];
    if (!read_line("Enter search keyword (title or category): ", keyword, sizeof(keyword))) {
        return;
    }
    todo_search_tasks(mgr, keyword);
}

static void handle_filter_priority(const TodoManager *mgr) {
    int priority = 0;
    if (!read_int("Enter priority level to filter (1-5): ", &priority) ||
        priority < PRIORITY_MIN || priority > PRIORITY_MAX) {
        printf("[Error] Invalid priority. Must be between 1 and 5.\n");
        return;
    }
    todo_filter_by_priority(mgr, priority);
}

static void handle_clear_all(TodoManager *mgr) {
    char confirm[16];
    if (!read_line("Are you sure you want to clear all pending tasks? (y/n): ",
                   confirm, sizeof(confirm))) {
        return;
    }
    if (confirm[0] == 'y' || confirm[0] == 'Y') {
        todo_clear_all(mgr);
        printf("[OK] All pending tasks cleared.\n");
    } else {
        printf("[Cancelled] Queue unchanged.\n");
    }
}

int main(int argc, char *argv[]) {
    const char *filepath = (argc > 1) ? argv[1] : DEFAULT_TASKS_FILE;

    TodoManager mgr;
    if (!todo_init(&mgr, filepath)) {
        fprintf(stderr, "[Fatal] Failed to initialize Priority To-Do Manager.\n");
        return 1;
    }

    print_banner();
    if (fileio_load(&mgr, mgr.filepath)) {
        printf("[Loaded] %zu task(s) loaded from \"%s\".\n",
               pq_size(&mgr.pq), mgr.filepath);
    } else {
        printf("[Info] Starting with an empty queue (file \"%s\" not found).\n",
               mgr.filepath);
    }

    bool running = true;
    while (running) {
        print_menu(&mgr);
        int choice = -1;
        if (!read_int("Select an option: ", &choice)) {
            if (feof(stdin)) {
                printf("\n[Info] End of input detected. Exiting.\n");
                break;
            }
            printf("[Error] Please enter a valid menu number.\n");
            continue;
        }

        switch (choice) {
            case 1:
                handle_add_task(&mgr);
                break;
            case 2:
                handle_peek_urgent(&mgr);
                break;
            case 3:
                handle_complete_urgent(&mgr);
                break;
            case 4:
                handle_undo_complete(&mgr);
                break;
            case 5:
                todo_print_sorted(&mgr);
                break;
            case 6:
                todo_print_heap_tree(&mgr);
                break;
            case 7:
                handle_reprioritize(&mgr);
                break;
            case 8:
                handle_delete_task(&mgr);
                break;
            case 9:
                handle_search(&mgr);
                break;
            case 10:
                handle_filter_priority(&mgr);
                break;
            case 11:
                todo_print_stats(&mgr);
                break;
            case 12:
                if (fileio_save(&mgr, mgr.filepath)) {
                    printf("[Saved] %zu task(s) written to \"%s\".\n",
                           pq_size(&mgr.pq), mgr.filepath);
                } else {
                    printf("[Error] Failed to save tasks to \"%s\".\n", mgr.filepath);
                }
                break;
            case 13:
                if (fileio_load(&mgr, mgr.filepath)) {
                    printf("[Reloaded] %zu task(s) loaded from \"%s\".\n",
                           pq_size(&mgr.pq), mgr.filepath);
                } else {
                    printf("[Error] Failed to load tasks from \"%s\".\n", mgr.filepath);
                }
                break;
            case 14:
                handle_clear_all(&mgr);
                break;
            case 0:
                if (mgr.dirty) {
                    char ans[16];
                    if (read_line("You have unsaved changes. Save before exiting? (y/n): ",
                                  ans, sizeof(ans)) &&
                        (ans[0] == 'y' || ans[0] == 'Y')) {
                        if (fileio_save(&mgr, mgr.filepath)) {
                            printf("[Saved] Tasks saved to \"%s\".\n", mgr.filepath);
                        } else {
                            printf("[Warning] Could not save tasks to \"%s\".\n", mgr.filepath);
                        }
                    }
                }
                running = false;
                printf("Goodbye!\n");
                break;
            default:
                printf("[Error] Unknown option %d. Choose 0-14.\n", choice);
                break;
        }
    }

    todo_destroy(&mgr);
    return 0;
}

