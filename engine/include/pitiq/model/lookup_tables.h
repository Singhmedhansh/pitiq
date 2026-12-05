/*
 * lookup_tables.h — precomputed integer curves (see scripts/gen_lookup_tables.py).
 * Using tables instead of exp()/log() keeps the engine free of floating point.
 */
#ifndef PITIQ_MODEL_LOOKUP_TABLES_H
#define PITIQ_MODEL_LOOKUP_TABLES_H

#include <stdint.h>

#define SIGMOID_TABLE_SIZE 257
#define EXPONENTIAL_TABLE_SIZE 64

extern const int32_t SIGMOID_PER_10000[SIGMOID_TABLE_SIZE];
extern const int32_t EXPONENTIAL_US[EXPONENTIAL_TABLE_SIZE];

/* sigmoid of x, where x is given in units of 1/32 (so 32 means 1.0).
   Values outside [-128, 128] are clamped. Linear between table points is
   not needed because the input is already an integer index. */
int32_t sigmoid_per_10000(int64_t x_in_32nds);

#endif
