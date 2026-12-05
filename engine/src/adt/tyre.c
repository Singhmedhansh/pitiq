#include "pitiq/adt/tyre.h"

Tyre tyre_new(Compound compound)
{
    Tyre tyre;
    tyre.compound = compound;
    tyre.age_laps = 0;
    return tyre;
}

void tyre_complete_lap(Tyre *tyre)
{
    tyre->age_laps++;
}

char compound_letter(Compound compound)
{
    switch (compound) {
    case COMPOUND_SOFT:   return 'S';
    case COMPOUND_MEDIUM: return 'M';
    case COMPOUND_HARD:   return 'H';
    default:              return '?';
    }
}

const char *compound_name(Compound compound)
{
    switch (compound) {
    case COMPOUND_SOFT:   return "soft";
    case COMPOUND_MEDIUM: return "medium";
    case COMPOUND_HARD:   return "hard";
    default:              return "unknown";
    }
}
