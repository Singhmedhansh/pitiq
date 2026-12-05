/*
 * main.c — PitIQ native command-line demonstration.
 *
 * Runs the same C engine as the web application, with no Node.js, browser,
 * WebAssembly or network needed. Usage:
 *   pitiq [--seed N] [--circuit monza|silverstone|monaco] [--laps N] [--cars N]
 *         [--no-incidents] [--no-weather] [--no-retirements] ["command; command; ..."]
 * With commands it runs them and exits; without, it starts an interactive prompt.
 */
#include "cli.h"

#include "pitiq/core/memory.h"

#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

static bool parse_options(int argc, char **argv, RaceConfig *config, int *first_command)
{
    *first_command = argc;
    for (int i = 1; i < argc; i++) {
        bool has_value = i + 1 < argc;
        if (strcmp(argv[i], "--seed") == 0 && has_value) {
            config->seed = strtoull(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--circuit") == 0 && has_value) {
            const CircuitSpec *spec = circuit_spec_by_key(argv[++i]);
            if (spec == NULL) {
                fprintf(stderr, "Unknown circuit '%s' (monza, silverstone, monaco).\n", argv[i]);
                return false;
            }
            config->circuit_id = spec->id;
        } else if (strcmp(argv[i], "--laps") == 0 && has_value) {
            config->laps = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--cars") == 0 && has_value) {
            config->car_count = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--no-incidents") == 0) {
            config->incidents = false;
        } else if (strcmp(argv[i], "--no-weather") == 0) {
            config->weather_changes = false;
        } else if (strcmp(argv[i], "--no-retirements") == 0) {
            config->retirements = false;
        } else if (strcmp(argv[i], "--help") == 0) {
            printf("usage: pitiq [--seed N] [--circuit monza|silverstone|monaco] [--laps N] [--cars N]\n"
                   "             [--no-incidents] [--no-weather] [--no-retirements] [\"cmd; cmd\"]\n");
            exit(0);
        } else if (argv[i][0] == '-' && argv[i][1] == '-') {
            fprintf(stderr, "Unknown option %s (try --help).\n", argv[i]);
            return false;
        } else {
            *first_command = i;
            return true;
        }
    }
    return true;
}

/* Runs "a; b; c" one command at a time. */
static bool run_script(Session *session, char *script)
{
    char *command = script;
    while (command != NULL) {
        char *separator = strchr(command, ';');
        if (separator != NULL) {
            *separator = '\0';
        }
        printf("\n> %s\n", command);
        if (!run_command(session, command)) {
            return false;
        }
        command = separator != NULL ? separator + 1 : NULL;
    }
    return true;
}

int main(int argc, char **argv)
{
    Session session;
    session.config = race_default_config();
    int first_command = argc;
    if (!parse_options(argc, argv, &session.config, &first_command)) {
        return 2;
    }
    printf("PitIQ — Formula 1 race strategy simulator (native C17 build)\n");
    printf("Simulated model with fictional teams and drivers; not real F1 data.\n");
    if (!session_start(&session)) {
        return 1;
    }
    if (first_command < argc) {
        for (int i = first_command; i < argc; i++) {
            if (!run_script(&session, argv[i])) {
                break;
            }
        }
    } else {
        char line[512];
        printf("\npitiq> ");
        fflush(stdout);
        while (fgets(line, sizeof line, stdin) != NULL) {
            line[strcspn(line, "\n")] = '\0';
            if (!run_script(&session, line)) {
                break;
            }
            printf("\npitiq> ");
            fflush(stdout);
        }
    }
    session_end(&session);
    if (pitiq_live_allocations() != 0) {
        fprintf(stderr, "warning: %" PRId64 " allocations not freed\n", pitiq_live_allocations());
        return 3;
    }
    return 0;
}
