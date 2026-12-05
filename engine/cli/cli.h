/* cli.h — shared declarations for the PitIQ command-line demonstration. */
#ifndef PITIQ_CLI_H
#define PITIQ_CLI_H

#include "pitiq/sim/race_engine.h"

#include <stdbool.h>
#include <stdio.h>

typedef struct Session {
    RaceConfig config;
    Race      *race;
    int32_t    log_printed;   /* log entries already shown */
} Session;

bool session_start(Session *session);
void session_end(Session *session);
/* Runs one command line; returns false when the user asked to quit. */
bool run_command(Session *session, char *line);

/* print_structures.c */
void format_time(int64_t us, char *out, size_t size);
void print_standings(const Race *race);
void print_pit_history(const Race *race, const Driver *driver);
void print_event_queue(const Race *race, bool show_heap);
void print_sectors(const Race *race);
void print_telemetry(const Driver *driver);
void print_bst(const Race *race);
void print_avl(const Race *race);
void print_driver_hash(const Race *race);
void print_team_hash(const Race *race);
void print_graph(const Race *race);
void print_matrix(const Race *race);
void print_search(const Race *race, int32_t start, bool breadth_first);
void print_pool(const Race *race);
void print_log(const Race *race, int32_t from, int32_t to);

#endif
