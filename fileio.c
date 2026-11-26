#include "fileio.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE_BUF_SIZE 512

static bool parse_task_line(const char *line, Task *out_task) {
    if (!line || !out_task) {
        return false;
    }

    char buf[LINE_BUF_SIZE];
    snprintf(buf, sizeof(buf), "%s", line);

    /* Strip trailing CR/LF */
    size_t len = strlen(buf);
    while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r')) {
        buf[--len] = '\0';
    }

    if (len == 0 || buf[0] == '#') {
        return false;
    }

    /* Format: id|priority|seq|category|deadline|title */
    char *fields[6] = {NULL};
    char *cursor = buf;
    for (int i = 0; i < 5; i++) {
        char *sep = strchr(cursor, '|');
        if (!sep) {
            return false;
        }
        *sep = '\0';
        fields[i] = cursor;
        cursor = sep + 1;
    }
    fields[5] = cursor;

    char *endptr = NULL;
    long id = strtol(fields[0], &endptr, 10);
    if (fields[0][0] == '\0' || *endptr != '\0' || id <= 0) {
        return false;
    }

    long priority = strtol(fields[1], &endptr, 10);
    if (fields[1][0] == '\0' || *endptr != '\0' ||
        priority < PRIORITY_MIN || priority > PRIORITY_MAX) {
        return false;
    }

    unsigned long long seq = strtoull(fields[2], &endptr, 10);
    if (fields[2][0] == '\0' || *endptr != '\0' || seq == 0) {
        return false;
    }

    Task task;
    memset(&task, 0, sizeof(Task));
    task.id = (int)id;
    task.priority = (int)priority;
    task.seq = seq;
    todo_sanitize_field(task.category, sizeof(task.category), fields[3], "General");
    todo_sanitize_field(task.deadline, sizeof(task.deadline), fields[4], "None");
    todo_sanitize_field(task.title, sizeof(task.title), fields[5], "");

    if (task.title[0] == '\0') {
        return false;
    }

    *out_task = task;
    return true;
}

bool fileio_save(TodoManager *mgr, const char *filepath) {
    if (!mgr) {
        return false;
    }

    const char *target = (filepath && filepath[0] != '\0') ? filepath : mgr->filepath;
    FILE *fp = fopen(target, "w");
    if (!fp) {
        return false;
    }

    fprintf(fp, "# Priority To-Do List Data File\n");
    fprintf(fp, "# Format: id|priority|seq|category|deadline|title\n");

    size_t n = pq_size(&mgr->pq);
    if (n > 0) {
        Task *sorted = (Task *)malloc(n * sizeof(Task));
        if (!sorted) {
            fclose(fp);
            return false;
        }

        size_t count = 0;
        if (!pq_get_sorted_tasks(&mgr->pq, sorted, n, &count)) {
            free(sorted);
            fclose(fp);
            return false;
        }

        for (size_t i = 0; i < count; i++) {
            fprintf(fp, "%d|%d|%llu|%s|%s|%s\n",
                    sorted[i].id,
                    sorted[i].priority,
                    sorted[i].seq,
                    sorted[i].category,
                    sorted[i].deadline,
                    sorted[i].title);
        }
        free(sorted);
    }

    if (fclose(fp) != 0) {
        return false;
    }

    mgr->dirty = false;
    return true;
}

bool fileio_load(TodoManager *mgr, const char *filepath) {
    if (!mgr) {
        return false;
    }

    const char *target = (filepath && filepath[0] != '\0') ? filepath : mgr->filepath;
    FILE *fp = fopen(target, "r");
    if (!fp) {
        return false;
    }

    PriorityQueue loaded;
    if (!pq_init(&loaded, 16)) {
        fclose(fp);
        return false;
    }

    int max_id = 0;
    unsigned long long max_seq = 0;
    char line[LINE_BUF_SIZE];

    while (fgets(line, sizeof(line), fp) != NULL) {
        Task t;
        if (parse_task_line(line, &t)) {
            if (!pq_push(&loaded, &t)) {
                pq_destroy(&loaded);
                fclose(fp);
                return false;
            }
            if (t.id > max_id) {
                max_id = t.id;
            }
            if (t.seq > max_seq) {
                max_seq = t.seq;
            }
        }
    }

    fclose(fp);

    pq_destroy(&mgr->pq);
    mgr->pq = loaded;
    mgr->next_id = max_id + 1;
    mgr->next_seq = max_seq + 1;
    mgr->has_last_completed = false;
    mgr->dirty = false;
    return true;
}

