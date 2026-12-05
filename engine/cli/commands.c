/* commands.c — parses and runs CLI commands. */
#include "cli.h"

#include "pitiq/bench/benchmarks.h"
#include "pitiq/core/memory.h"
#include "pitiq/model/tyre_model.h"

#include <ctype.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

#define MAX_WORDS 16

bool session_start(Session *session)
{
    session->race = race_create(&session->config);
    session->log_printed = 0;
    if (session->race == NULL) {
        printf("Could not create the race (check --circuit, --laps 5..100 and --cars 2..22).\n");
        return false;
    }
    printf("New race: %s, %d laps, %d cars, seed %" PRIu64 ". Type 'help' for commands.\n",
           session->race->circuit.spec->name, (int)session->race->config.laps, (int)session->race->car_count,
           session->config.seed);
    return true;
}

void session_end(Session *session)
{
    race_destroy(session->race);
    session->race = NULL;
}

static void print_help(void)
{
    printf(
        "Commands (separate several with ';'):\n"
        "  race laps N | race events N | race end   advance the simulation\n"
        "  standings                               timing tower + doubly linked list\n"
        "  pits CODE                               pit-stop history (singly linked list)\n"
        "  events [heap]                           pending events (priority queue / binary heap)\n"
        "  log [N]                                 last N race events (default 15)\n"
        "  strategy CODE [stops N] [step N] [top K] [budget N]\n"
        "                                          tree search for that car from now\n"
        "  bench [quick] [CASE]                    measured benchmarks (lookup events trees sort strategy queues)\n"
        "  inspect sectors | telemetry CODE | bst | avl | drivers | teams | graph | matrix\n"
        "          | bfs V | dfs V | pool | outbox\n"
        "  sc | vsc | rain | retire CODE           race-control demonstrations\n"
        "  reset                                   same seed and settings, from the start\n"
        "  help | quit\n"
        "Driver codes: VER NOR LEC RUS ALO SAI GAS LAW BEA HUL PER HAD PIA HAM ANT STR ALB COL LIN CAM BOR BOT\n");
}

static int32_t split(char *line, char **words)
{
    int32_t count = 0;
    char *cursor = line;
    while (*cursor != '\0' && count < MAX_WORDS) {
        while (isspace((unsigned char)*cursor)) {
            cursor++;
        }
        if (*cursor == '\0') {
            break;
        }
        words[count++] = cursor;
        while (*cursor != '\0' && !isspace((unsigned char)*cursor)) {
            cursor++;
        }
        if (*cursor != '\0') {
            *cursor++ = '\0';
        }
    }
    return count;
}

static Driver *driver_arg(Session *session, int32_t count, char **words, int32_t index)
{
    if (index >= count) {
        printf("Give a driver code, e.g. VER.\n");
        return NULL;
    }
    char code[DRIVER_CODE_LENGTH] = {0};
    for (int32_t i = 0; i < DRIVER_CODE_LENGTH - 1 && words[index][i] != '\0'; i++) {
        code[i] = (char)toupper((unsigned char)words[index][i]);
    }
    Driver *driver = race_find_driver(session->race, code);   /* hash table lookup */
    if (driver == NULL) {
        printf("No driver with code '%s' in this race.\n", code);
    }
    return driver;
}

static int64_t number_after(int32_t count, char **words, const char *key, int64_t fallback)
{
    for (int32_t i = 0; i + 1 < count; i++) {
        if (strcmp(words[i], key) == 0) {
            return strtoll(words[i + 1], NULL, 10);
        }
    }
    return fallback;
}

static void flush_log(Session *session)
{
    int32_t indices[OUTBOX_CAPACITY];
    int32_t drained = race_drain_outbox(session->race, indices, OUTBOX_CAPACITY);   /* simple queue */
    int32_t from = session->race->log_count - drained;
    int32_t shown_from = drained > 12 ? session->race->log_count - 12 : from;
    if (drained > 12) {
        printf("  ... %d earlier events (use 'log N' to see more)\n", (int)(drained - 12));
    }
    print_log(session->race, shown_from, session->race->log_count);
    session->log_printed = session->race->log_count;
}

static void command_strategy(Session *session, int32_t count, char **words)
{
    Driver *driver = driver_arg(session, count, words, 1);
    if (driver == NULL) {
        return;
    }
    if (driver->status != DRIVER_RUNNING) {
        printf("%s is not running.\n", driver->code);
        return;
    }
    StrategyInput input = race_strategy_input(session->race, driver);
    input.max_stops = (int32_t)number_after(count, words, "stops", 3);
    input.lap_step = (int32_t)number_after(count, words, "step", 1);
    input.top_k = (int32_t)number_after(count, words, "top", 5);
    input.node_budget = number_after(count, words, "budget", 2000000);
    StrategySearch search;
    if (!strategy_search_begin(&search, &input)) {
        printf("Cannot search from here (race nearly over?).\n");
        return;
    }
    strategy_search_run(&search);
    RankedStrategy ranked[STRATEGY_MAX_K];
    int32_t n = strategy_search_results(&search, ranked, STRATEGY_MAX_K);
    printf("\nStrategy search for %s from lap %d (%s, %d laps old), weather %s\n", driver->code, (int)input.laps_done,
           compound_name(input.current_compound), (int)input.current_age, weather_name(input.weather));
    printf("  constraints: max %d stops, pit laps every %d lap(s), min stint %d, top %d, budget %" PRId64 " nodes\n",
           (int)input.max_stops, (int)input.lap_step, (int)input.min_stint, (int)input.top_k, input.node_budget);
    printf("  result: %s\n", search.status == SEARCH_EXHAUSTIVE
               ? "EXHAUSTIVE WITHIN CONSTRAINTS (best on this grid and model)"
               : (search.status == SEARCH_BUDGET_LIMITED ? "BUDGET-LIMITED: best found, better may exist" : "FAILED"));
    printf("  nodes generated %" PRId64 ", expanded %" PRId64 ", strategies evaluated %" PRId64 ", peak stack %d, %.2f ms\n",
           search.nodes_generated, search.nodes_expanded, search.strategies_evaluated, (int)search.peak_stack,
           (double)search.elapsed_ns / 1e6);
    printf("  rejected: tyre too old %" PRId64 ", stint too short %" PRId64 ", one compound %" PRId64 ", pruned by bound %" PRId64 "\n",
           search.rejected[REJECT_STINT_TOO_LONG], search.rejected[REJECT_STINT_TOO_SHORT],
           search.rejected[REJECT_ONE_COMPOUND], search.rejected[REJECT_BOUND]);
    for (int32_t i = 0; i < n; i++) {
        char description[64], time[24];
        strategy_plan_describe(&ranked[i].plan, description, (int32_t)sizeof description);
        format_time(ranked[i].predicted_us, time, sizeof time);
        printf("  %d. %-24s %d stop(s)  predicted %s  %s\n", (int)i + 1, description,
               (int)strategy_plan_stop_count(&ranked[i].plan), time, i == 0 ? "<- recommended" : "");
    }
    StrategyPlan fixed = strategy_fixed_baseline(&input);
    int64_t fixed_time = strategy_evaluate_plan(&input, &fixed, NULL);
    if (fixed_time > 0 && n > 0) {
        char description[64];
        strategy_plan_describe(&fixed, description, (int32_t)sizeof description);
        printf("  fixed-rule baseline %s: %+.3f s vs recommended\n", description,
               (double)(fixed_time - ranked[0].predicted_us) / 1e6);
    } else if (fixed_time < 0) {
        printf("  fixed-rule baseline: no legal plan from this state (equal stints do not fit the tyre rules)\n");
    }
    printf("  (format: compound-endlap, e.g. M-22 H-53 = mediums to lap 22, hards to the finish)\n");
    strategy_search_end(&search);
}

static int64_t json_number(const char *text, const char *object_key, const char *key)
{
    const char *start = text;
    if (object_key != NULL) {
        char pattern[64];
        snprintf(pattern, sizeof pattern, "\"%s\":{", object_key);
        start = strstr(text, pattern);
        if (start == NULL) {
            return -1;
        }
    }
    char pattern[64];
    snprintf(pattern, sizeof pattern, "\"%s\":", key);
    const char *found = strstr(start, pattern);
    return found == NULL ? -1 : strtoll(found + strlen(pattern), NULL, 10);
}

static void command_bench(int32_t count, char **words)
{
    BenchOptions options = bench_default_options();
    options.quick = false;
    int32_t only = -1;
    for (int32_t i = 1; i < count; i++) {
        if (strcmp(words[i], "quick") == 0) {
            options.quick = true;
            options.samples = 7;
            options.warmups = 2;
            options.min_sample_ns = 2000000;
        }
        for (int32_t c = 0; c < BENCH_CASE_COUNT; c++) {
            if (strcmp(words[i], bench_case_key((BenchCase)c)) == 0) {
                only = c;
            }
        }
    }
    printf("\nBenchmarks (native C, clock resolution %" PRId64 " ns; %d samples, %d warm-ups, >= %.0f ms per sample)\n",
           bench_timer_resolution_ns(), (int)options.samples, (int)options.warmups, (double)options.min_sample_ns / 1e6);
    printf("Times are medians per run on THIS machine [interquartile range]; operation counts are exact.\n");
    JsonWriter json;
    if (!json_init(&json)) {
        return;
    }
    for (int32_t c = 0; c < BENCH_CASE_COUNT; c++) {
        if (only >= 0 && c != only) {
            continue;
        }
        printf("\n%s\n", bench_case_key((BenchCase)c));
        for (int32_t s = 0; s < bench_size_count((BenchCase)c, options.quick); s++) {
            json_clear(&json);
            if (!bench_run((BenchCase)c, s, &options, &json)) {
                printf("  size %d failed\n", (int)bench_size((BenchCase)c, s, options.quick));
                continue;
            }
            const char *t = json.text;
            int64_t a = json_number(t, "a", "medianNs"), b = json_number(t, "b", "medianNs");
            /* A/B below 1 means B is the slower one (the strategy search does far more
               work than a fixed rule); print it as "B Nx slower" rather than "0.0x". */
            char ratio[32];
            if (a > 0 && b > 0 && a * 2 >= b) {          /* A/B >= 0.5: show it as a plain ratio */
                snprintf(ratio, sizeof ratio, "A/B %.1fx", (double)a / (double)b);
            } else if (a > 0 && b > 0) {
                snprintf(ratio, sizeof ratio, "B %.0fx slower", (double)b / (double)a);
            } else {
                snprintf(ratio, sizeof ratio, "A/B -");
            }
            static const char *const CIRCUIT_NAMES[] = {"monza", "silverstone", "monaco"};
            int32_t size = bench_size((BenchCase)c, s, options.quick);
            if (c == BENCH_STRATEGY && size >= 0 && size < 3) {
                printf("  %-8s", CIRCUIT_NAMES[size]);
            } else {
                printf("  n=%-6d", (int)size);
            }
            printf(" A %12.3f us [%.3f-%.3f]  ops %-10" PRId64 " | B %12.3f us [%.3f-%.3f]  ops %-10" PRId64 " | %s\n",
                   (double)a / 1e3,
                   (double)json_number(t, "a", "q1Ns") / 1e3, (double)json_number(t, "a", "q3Ns") / 1e3,
                   json_number(t, "a", "comparisons") + json_number(t, "a", "nodeVisits") + json_number(t, "a", "elementMoves") + json_number(t, "a", "probes"),
                   (double)b / 1e3, (double)json_number(t, "b", "q1Ns") / 1e3, (double)json_number(t, "b", "q3Ns") / 1e3,
                   json_number(t, "b", "comparisons") + json_number(t, "b", "nodeVisits") + json_number(t, "b", "elementMoves") + json_number(t, "b", "probes"),
                   ratio);
            if (c == BENCH_STRATEGY) {
                int64_t fixed = json_number(t, NULL, "predictedA"), searched = json_number(t, NULL, "predictedB");
                if (fixed > 0 && searched > 0) {
                    printf("           predicted race time: fixed rule %.3f s, tree search %.3f s (gain %.3f s, %" PRId64 " nodes)\n",
                           (double)fixed / 1e6, (double)searched / 1e6, (double)(fixed - searched) / 1e6,
                           json_number(t, NULL, "nodesGenerated"));
                } else {
                    printf("           a plan broke a rule (fixed %" PRId64 ", search %" PRId64 "); no gain reported\n", fixed, searched);
                }
            }
            if (c == BENCH_TREES) {
                printf("           heights: BST %" PRId64 ", AVL %" PRId64 "\n", json_number(t, NULL, "heightA"), json_number(t, NULL, "heightB"));
            }
        }
    }
    printf("\nA = first (simpler) implementation, B = second. ops = comparisons + visits + moves + probes.\n");
    json_destroy(&json);
}

static void command_inspect(Session *session, int32_t count, char **words)
{
    Race *race = session->race;
    const char *what = count > 1 ? words[1] : "";
    if (strcmp(what, "sectors") == 0) print_sectors(race);
    else if (strcmp(what, "telemetry") == 0) { Driver *d = driver_arg(session, count, words, 2); if (d) print_telemetry(d); }
    else if (strcmp(what, "bst") == 0) print_bst(race);
    else if (strcmp(what, "avl") == 0) print_avl(race);
    else if (strcmp(what, "drivers") == 0) print_driver_hash(race);
    else if (strcmp(what, "teams") == 0) print_team_hash(race);
    else if (strcmp(what, "graph") == 0) print_graph(race);
    else if (strcmp(what, "matrix") == 0) print_matrix(race);
    else if (strcmp(what, "bfs") == 0) print_search(race, count > 2 ? atoi(words[2]) : race->circuit.pit_entry_vertex, true);
    else if (strcmp(what, "dfs") == 0) print_search(race, count > 2 ? atoi(words[2]) : race->circuit.pit_entry_vertex, false);
    else if (strcmp(what, "pool") == 0) print_pool(race);
    else if (strcmp(what, "outbox") == 0) {
        printf("\nOutbox — simple queue: front %d, rear %d, capacity %d, %d waiting, false-full refusals %d\n",
               (int)race->outbox.front, (int)race->outbox.rear, (int)race->outbox.capacity,
               (int)simple_queue_size(&race->outbox), (int)race->outbox.false_full_events);
    } else {
        printf("inspect what? sectors | telemetry CODE | bst | avl | drivers | teams | graph | matrix | bfs V | dfs V | pool | outbox\n");
    }
}

bool run_command(Session *session, char *line)
{
    char *words[MAX_WORDS];
    int32_t count = split(line, words);
    if (count == 0) {
        return true;
    }
    for (char *c = words[0]; *c != '\0'; c++) {
        *c = (char)tolower((unsigned char)*c);
    }
    Race *race = session->race;
    const char *cmd = words[0];

    if (strcmp(cmd, "quit") == 0 || strcmp(cmd, "exit") == 0) {
        return false;
    } else if (strcmp(cmd, "help") == 0) {
        print_help();
    } else if (strcmp(cmd, "race") == 0) {
        int32_t processed = 0;
        if (count > 1 && strcmp(words[1], "end") == 0) {
            processed = race_run_to_finish(race);
        } else if (count > 2 && strcmp(words[1], "events") == 0) {
            processed = race_step_events(race, atoi(words[2]));
        } else {
            int32_t laps = count > 2 ? atoi(words[2]) : (count > 1 ? atoi(words[1]) : 1);
            processed = race_advance_laps(race, laps > 0 ? laps : 1);
        }
        printf("Processed %d events. Leader on lap %d of %d.\n", (int)processed, (int)race->leader_laps, (int)race->config.laps);
        flush_log(session);
    } else if (strcmp(cmd, "standings") == 0) {
        print_standings(race);
    } else if (strcmp(cmd, "pits") == 0) {
        Driver *driver = driver_arg(session, count, words, 1);
        if (driver != NULL) print_pit_history(race, driver);
    } else if (strcmp(cmd, "events") == 0) {
        print_event_queue(race, count > 1 && strcmp(words[1], "heap") == 0);
    } else if (strcmp(cmd, "log") == 0) {
        int32_t n = count > 1 ? atoi(words[1]) : 15;
        print_log(race, race->log_count - n < 0 ? 0 : race->log_count - n, race->log_count);
    } else if (strcmp(cmd, "strategy") == 0) {
        command_strategy(session, count, words);
    } else if (strcmp(cmd, "bench") == 0) {
        command_bench(count, words);
    } else if (strcmp(cmd, "inspect") == 0) {
        command_inspect(session, count, words);
    } else if (strcmp(cmd, "sc") == 0) {
        printf(race_force_safety_car(race) ? "Safety car requested.\n" : "Not possible now.\n");
    } else if (strcmp(cmd, "vsc") == 0) {
        printf(race_force_vsc(race) ? "VSC requested.\n" : "Not possible now.\n");
    } else if (strcmp(cmd, "rain") == 0) {
        printf(race_force_rain(race) ? "Rain requested.\n" : "Not possible now.\n");
    } else if (strcmp(cmd, "retire") == 0) {
        Driver *driver = driver_arg(session, count, words, 1);
        if (driver != NULL) printf(race_force_retirement(race, driver->id) ? "Retirement scheduled.\n" : "Not possible now.\n");
    } else if (strcmp(cmd, "digest") == 0) {
        /* One JSON line used by the native-vs-WebAssembly determinism test. */
        printf("{\"seed\":%" PRIu64 ",\"circuit\":%d,\"events\":%" PRId64 ",\"logCount\":%d,\"logHash\":%u,\"clockUs\":%" PRId64 ",\"order\":[",
               race->config.seed, (int)race->config.circuit_id, race->events_processed, (int)race->log_count,
               (unsigned)race->log_hash, race->clock_us);
        int32_t first = 1;
        for (const DListNode *node = race->standings.head; node != NULL; node = node->next) {
            printf("%s\"%s\"", first ? "" : ",", node->driver->code);
            first = 0;
        }
        printf("]}\n");
    } else if (strcmp(cmd, "dump-log") == 0) {
        JsonWriter json;
        if (json_init(&json)) {
            race_log_to_json(race, &json, 0, race->log_count);
            printf("%s\n", json.text);
            json_destroy(&json);
        }
    } else if (strcmp(cmd, "reset") == 0) {
        session_end(session);
        session_start(session);
    } else {
        printf("Unknown command '%s'. Type 'help'.\n", cmd);
    }
    return true;
}
