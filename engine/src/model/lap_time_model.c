#include "pitiq/model/lap_time_model.h"

#include "pitiq/model/lookup_tables.h"
#include "pitiq/model/tyre_model.h"

int64_t div_round(int64_t numerator, int64_t denominator)
{
    int64_t quotient = numerator / denominator;
    int64_t remainder = numerator % denominator;
    if (remainder < 0) {                     /* make the remainder non-negative */
        remainder += denominator;
        quotient -= 1;
    }
    int64_t twice = remainder * 2;
    if (twice > denominator || (twice == denominator && (quotient % 2) != 0)) {
        quotient += 1;                       /* round half to even */
    }
    return quotient;
}

int32_t fuel_at_lap_g(const LapModel *model, int32_t lap)
{
    int64_t burned = (int64_t)FUEL_START_G * (lap - 1) / model->race_laps;
    int64_t fuel = FUEL_START_G - burned;
    return (int32_t)(fuel < 0 ? 0 : fuel);
}

/* @lab:begin lap_time_us */
int64_t lap_time_us(const LapModel *model, Compound compound, int32_t tyre_age, int32_t lap,
                    int64_t driver_offset_us, Weather weather)
{
    int64_t time = model->base_lap_us;
    time += compound_params(compound)->pace_offset_us;                    /* softer = faster */
    time += tyre_wear_us(compound, tyre_age, model->abrasiveness_permille); /* older = slower */
    time += (int64_t)FUEL_US_PER_KG * fuel_at_lap_g(model, lap) / 1000;   /* heavier = slower */
    time += driver_offset_us;
    time += weather_penalty_us(weather, compound);
    return time;
}
/* @lab:end */

int64_t gaussian_noise_us(Pcg32 *rng, int64_t sigma_us)
{
    int64_t sum = 0;
    for (int i = 0; i < 12; i++) {
        sum += (int64_t)pcg32_below(rng, 65536u);
    }
    /* sum has mean 393210 and standard deviation ~65536 */
    int64_t noise = div_round((2 * sum - 786420) * sigma_us, 131072);
    if (noise > 3 * sigma_us) {
        noise = 3 * sigma_us;
    }
    if (noise < -3 * sigma_us) {
        noise = -3 * sigma_us;
    }
    return noise;
}

int64_t stationary_time_us(Pcg32 *rng)
{
    int64_t time = STATIONARY_BASE_US + EXPONENTIAL_US[pcg32_below(rng, EXPONENTIAL_TABLE_SIZE)];
    return time > STATIONARY_MAX_US ? STATIONARY_MAX_US : time;
}
