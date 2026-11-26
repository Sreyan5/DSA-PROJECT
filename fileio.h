#ifndef FILEIO_H
#define FILEIO_H

#include "todo.h"

/* Save all pending tasks in priority order to disk. */
bool fileio_save(TodoManager *mgr, const char *filepath);

/* Load tasks from disk into the priority queue (replaces current queue contents). */
bool fileio_load(TodoManager *mgr, const char *filepath);

#endif /* FILEIO_H */

