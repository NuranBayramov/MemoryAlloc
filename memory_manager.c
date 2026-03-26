#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#define MEMORY_SIZE  256        /* total memory in MB */
#define MAX_NAME     32
#define LOG_FILE     "memory_log.txt"

/* global log file handle â€” opened in main, closed at the end */
FILE *log_fp = NULL;

/* write a line to both stdout and the log file at the same time */
void log_print(const char *fmt, ...) {
    va_list args;

    /* print to console */
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);

    /* print to log file */
    if (log_fp != NULL) {
        va_start(args, fmt);
        vfprintf(log_fp, fmt, args);
        va_end(args);
        fflush(log_fp);   /* flush so the file is always up to date */
    }
}

/* each node in the linked list is either a process or a free hole */
typedef struct Node {
    char name[MAX_NAME];  /* process name, or "FREE" if hole */
    int start;            /* start address in MB */
    int size;             /* size in MB */
    int is_free;          /* 1 = hole, 0 = process */
    struct Node *next;
} Node;

/* global head of linked list */
Node *head = NULL;

/* next_fit remembers where it left off */
Node *next_fit_ptr = NULL;

/* ---- linked list helpers ---- */

Node *make_node(const char *name, int start, int size, int is_free) {
    Node *n = (Node *)malloc(sizeof(Node));
    strncpy(n->name, name, MAX_NAME - 1);
    n->name[MAX_NAME - 1] = '\0';
    n->start = start;
    n->size  = size;
    n->is_free = is_free;
    n->next  = NULL;
    return n;
}

/* initialize memory as one big free hole */
void init_memory() {
    head = make_node("FREE", 0, MEMORY_SIZE, 1);
    next_fit_ptr = head;
    log_print("[INIT] Memory initialized: %d MB total, one free hole.\n\n", MEMORY_SIZE);
}

/* print current memory map */
void print_memory() {
    log_print("  +-----------+--------+--------+----------+\n");
    log_print("  | Segment   | Start  | Size   | Status   |\n");
    log_print("  +-----------+--------+--------+----------+\n");
    Node *cur = head;
    while (cur != NULL) {
        log_print("  | %-9s | %4d MB | %4d MB | %-8s |\n",
               cur->name, cur->start, cur->size,
               cur->is_free ? "FREE" : "USED");
        cur = cur->next;
    }
    log_print("  +-----------+--------+--------+----------+\n\n");
}

/* merge adjacent free holes â€” called after every deallocation */
void merge_holes() {
    Node *cur = head;
    while (cur != NULL && cur->next != NULL) {
        if (cur->is_free && cur->next->is_free) {
            /* merge next into cur */
            Node *to_delete = cur->next;
            cur->size += to_delete->size;
            cur->next  = to_delete->next;
            /* if next_fit was pointing at the deleted node, reset it */
            if (next_fit_ptr == to_delete)
                next_fit_ptr = cur;
            free(to_delete);
            /* don't advance cur â€” check again in case three holes in a row */
        } else {
            cur = cur->next;
        }
    }
}

/* split a free hole: give 'size' MB to a process, leave the rest as a hole */
void split_node(Node *hole, const char *proc_name, int size) {
    int leftover = hole->size - size;
    /* turn this node into the process */
    strncpy(hole->name, proc_name, MAX_NAME - 1);
    hole->name[MAX_NAME - 1] = '\0';
    hole->size    = size;
    hole->is_free = 0;

    if (leftover > 0) {
        /* insert a new free hole right after */
        Node *new_hole = make_node("FREE", hole->start + size, leftover, 1);
        new_hole->next = hole->next;
        hole->next     = new_hole;
        /* if next_fit was pointing at the hole we just split, move it forward */
        if (next_fit_ptr == hole)
            next_fit_ptr = new_hole;
    }
}

/* ---- allocation algorithms ---- */

/* first fit: scan from beginning, take first hole big enough */
int first_fit(const char *proc_name, int size) {
    Node *cur = head;
    while (cur != NULL) {
        if (cur->is_free && cur->size >= size) {
            split_node(cur, proc_name, size);
            return 1;
        }
        cur = cur->next;
    }
    return 0; /* no hole found */
}

/* next fit: like first fit but starts from where we left off */
int next_fit(const char *proc_name, int size) {
    /* if pointer is NULL or invalid, start from head */
    if (next_fit_ptr == NULL)
        next_fit_ptr = head;

    Node *start_node = next_fit_ptr;
    Node *cur        = next_fit_ptr;

    /* search from current position to end */
    while (cur != NULL) {
        if (cur->is_free && cur->size >= size) {
            next_fit_ptr = cur->next ? cur->next : head;
            split_node(cur, proc_name, size);
            return 1;
        }
        cur = cur->next;
    }

    /* wrap around: search from head to start_node */
    cur = head;
    while (cur != NULL && cur != start_node) {
        if (cur->is_free && cur->size >= size) {
            next_fit_ptr = cur->next ? cur->next : head;
            split_node(cur, proc_name, size);
            return 1;
        }
        cur = cur->next;
    }

    return 0;
}

/* best fit: search entire list, pick smallest hole that fits */
int best_fit(const char *proc_name, int size) {
    Node *best = NULL;
    Node *cur  = head;
    while (cur != NULL) {
        if (cur->is_free && cur->size >= size) {
            if (best == NULL || cur->size < best->size)
                best = cur;
        }
        cur = cur->next;
    }
    if (best == NULL) return 0;
    split_node(best, proc_name, size);
    return 1;
}

/* worst fit: pick the largest hole available */
int worst_fit(const char *proc_name, int size) {
    Node *worst = NULL;
    Node *cur   = head;
    while (cur != NULL) {
        if (cur->is_free && cur->size >= size) {
            if (worst == NULL || cur->size > worst->size)
                worst = cur;
        }
        cur = cur->next;
    }
    if (worst == NULL) return 0;
    split_node(worst, proc_name, size);
    return 1;
}

/* ---- deallocation ---- */

/* free a process by name â€” merge adjacent holes afterwards */
int deallocate(const char *proc_name) {
    Node *cur = head;
    int found = 0;
    while (cur != NULL) {
        if (!cur->is_free && strcmp(cur->name, proc_name) == 0) {
            cur->is_free = 1;
            strcpy(cur->name, "FREE");
            found = 1;
            break;
        }
        cur = cur->next;
    }
    if (found)
        merge_holes();
    return found;
}

/* ---- workload runner ---- */

/* run a fixed workload with a chosen algorithm
   algo: 1=first, 2=next, 3=best, 4=worst */
void run_workload(int algo) {
    /* workload: pairs of (operation, process_name, size)
       operation: 'A' = allocate, 'D' = deallocate              */
    struct {
        char op;
        char name[MAX_NAME];
        int  size; /* only used for 'A' */
    } workload[] = {
        {'A', "P1",  40},
        {'A', "P2",  20},
        {'A', "P3",  50},
        {'A', "P4",  30},
        {'D', "P2",   0},
        {'A', "P5",  15},
        {'D', "P1",   0},
        {'A', "P6",  60},
        {'D', "P3",   0},
        {'A', "P7",  25},
        {'D', "P4",   0},
        {'A', "P8",  10},
    };
    int n = sizeof(workload) / sizeof(workload[0]);

    const char *algo_names[] = {"", "First Fit", "Next Fit", "Best Fit", "Worst Fit"};
    log_print("========================================\n");
    log_print("  Running Algorithm: %s\n", algo_names[algo]);
    log_print("========================================\n\n");

    init_memory();

    for (int i = 0; i < n; i++) {
        if (workload[i].op == 'A') {
            log_print("[ALLOCATE] %s requests %d MB\n", workload[i].name, workload[i].size);
            int ok = 0;
            if      (algo == 1) ok = first_fit(workload[i].name, workload[i].size);
            else if (algo == 2) ok = next_fit (workload[i].name, workload[i].size);
            else if (algo == 3) ok = best_fit (workload[i].name, workload[i].size);
            else if (algo == 4) ok = worst_fit(workload[i].name, workload[i].size);

            if (ok)
                log_print("  -> Allocated %d MB to %s successfully.\n", workload[i].size, workload[i].name);
            else
                log_print("  -> FAILED: not enough contiguous memory for %s (%d MB).\n",
                       workload[i].name, workload[i].size);
        } else {
            log_print("[DEALLOCATE] %s terminates\n", workload[i].name);
            int ok = deallocate(workload[i].name);
            if (ok)
                log_print("  -> Memory freed and holes merged if adjacent.\n");
            else
                log_print("  -> WARNING: process %s not found in memory.\n", workload[i].name);
        }

        log_print("  Memory state after operation:\n");
        print_memory();
    }
}

/* ---- main ---- */

int main() {
    /* open log file for writing (overwrites previous run) */
    log_fp = fopen(LOG_FILE, "w");
    if (log_fp == NULL) {
        fprintf(stderr, "Warning: could not open %s for writing. Logging to console only.\n", LOG_FILE);
    } else {
        printf("Logging to file: %s\n\n", LOG_FILE);
    }

    log_print("=== Contiguous Memory Manager Simulation ===\n");
    log_print("    Total Memory: %d MB\n\n", MEMORY_SIZE);

    /* run all four algorithms one by one */
    for (int algo = 1; algo <= 4; algo++) {
        /* reset linked list before each run */
        Node *cur = head;
        while (cur != NULL) {
            Node *tmp = cur->next;
            free(cur);
            cur = tmp;
        }
        head = NULL;
        next_fit_ptr = NULL;

        run_workload(algo);
        log_print("\n");
    }

    /* clean up */
    Node *cur = head;
    while (cur != NULL) {
        Node *tmp = cur->next;
        free(cur);
        cur = tmp;
    }

    log_print("=== Simulation complete. ===\n");

    if (log_fp != NULL) {
        fclose(log_fp);
        printf("\nLog saved to: %s\n", LOG_FILE);
    }

    return 0;
}
