# PitIQ — Simulation Model (revision 2: integer / fixed-point)

**Every number in this document is a simulation assumption.** Values are chosen to give plausible race behaviour and are tunable per circuit. They are not fitted to, and make no claim to reproduce, real Formula 1 telemetry. Values marked *(rule of thumb)* are widely quoted approximations, still treated here as assumptions.

## 0. Units

The engine contains **no floating-point arithmetic**. Native and WebAssembly builds must produce byte-identical results, and IEEE floating point is not relied on for that.

| Quantity | Engine type and unit |
|---|---|
| Time | `int64_t` microseconds (µs) |
| Fuel mass | `int32_t` grams |
| Distance | `int32_t` millimetres (graph weights in metres) |
| Probability | integer parts per 10,000 (`pcg32_chance(rng, p)` draws uniformly below 10,000 and compares) |
| Model coefficients | integers in µs per unit (e.g. µs per lap of tyre age) |
| Display | JavaScript / the CLI convert µs to seconds for printing only |

Division is C integer division, which truncates toward zero on every platform (C99 and later); the noise term uses the rounding helper `div_round()`. Either way the result is identical on every compiler and in WebAssembly.

## 1. Lap and sector time

For driver *d* on lap *l*, sector *s* with share `share_ppm[s]` (parts per million; the shares sum to 1,000,000):

```
lap_us     = base_us[circuit]
           + compound_offset_us[k]
           + tyre_wear_us(k, age)                 §2
           + fuel_us_per_kg × fuel_g(l) / 1000
           + driver_offset_us[d]
           + weather_penalty_us(w, k)             §6
sector_us  = lap_us × share_ppm[s] / 1,000,000
           × neutralisation_factor_permille / 1000   (1000 green, 1400 VSC, 1600 SC)
           + traffic_us(d, s)                     §3
           + noise_us(d, s)                       §1.1
```

| Parameter | Default (integer) | Meaning |
|---|---|---|
| `base_us` | Monza-like 81,000,000; Silverstone-like 88,000,000; Monaco-like 73,000,000 | Reference lap, new mediums, empty tank |
| `compound_offset_us` | Soft −600,000; Medium 0; Hard +450,000 | Fresh-tyre pace |
| `fuel_us_per_kg` | 30,000 *(rule of thumb: ~0.03 s/kg)* | Fuel effect |
| `fuel_g(l)` | 100,000 − burn × (l − 1), burn = 100,000 / laps | Fuel at lap start |
| `driver_offset_us` | team car offset (0 to +880,000) + driver skill (−150,000 to +60,000) + a per-seed draw in [−150,000, +150,000] | Car and driver pace |
| `consistency_us` | 80,000 – 250,000 | Lap-time spread per driver |

### 1.1 Noise without floating point

Gaussian noise via Box–Muller needs `log` and `cos`. Instead the engine uses the **Irwin–Hall** approximation: the sum *S* of 12 uniform integers in [0, 65535] has mean 393,210 and standard deviation ≈ 65,536, so `noise_us = (2 × S − 786,420) × consistency_us / 131,072`, clamped to ±3 × `consistency_us`. This is approximately normal, integer-only, and identical on every platform.

## 2. Tyre degradation

```
tyre_wear_us(k, a) = linear_us[k] × a + square_us[k] × a²                         a ≤ cliff[k]
                   = linear_us[k] × a + square_us[k] × a² + cliff_us[k] × (a − cliff[k])²   a > cliff[k]
```

| Compound | `linear_us` (µs/lap) | `square_us` (µs/lap²) | `cliff` (laps) | `cliff_us` (µs/lap²) |
|---|---|---|---|---|
| Soft | 70,000 | 2,000 | 18 | 60,000 |
| Medium | 45,000 | 1,000 | 30 | 40,000 |
| Hard | 30,000 | 600 | 42 | 30,000 |

Circuit abrasiveness scales `linear_us` and `square_us` by a per-mille factor (800 – 1300).

## 3. Traffic and overtaking

- Dirty air: if the gap to the car ahead is below 1,200,000 µs, the follower loses `150,000 × (1,200,000 − gap) / 1,200,000` µs in that sector.
- An attempt happens when the follower would reach the end of the sector less than 200,000 µs after the car ahead (`ATTEMPT_RANGE_US`), whichever car is faster; a slower car simply has a low chance.
- Success probability `p = sigmoid(6 × (Δpace_s − difficulty_s))`. The sigmoid is a **precomputed 257-entry lookup table** in `model/lookup_tables.c` (input in 1/32-second steps from −4 s to +4 s, clamped outside; output in parts per 10,000). The input is already an integer index, so no interpolation is needed. The table is generated once by a script and committed, so the engine never evaluates `exp`.
- Overtaking difficulty: Monza-like 0.3 s, Silverstone-like 0.6 s, Monaco-like 2.2 s (stored in µs). *Revised in Phase 4 after full-race runs: with the original 0.2 / 0.4 / 1.4 s, Monaco produced about 80 on-track passes per race, which is not credible for that circuit.*
- Success ⇒ `dlist_swap_adjacent(...)` and a time cost of 100,000 µs to the passer only (`PASSER_COST_US`). The passed car's already-scheduled sector event is not moved, so no event in the heap ever has to be re-keyed. Failure ⇒ gap reset to 300,000 µs.

## 4. Pit stops

```
pit_loss_us = pit_lane_us[circuit] × neutralisation_permille / 1000 + stationary_us
stationary_us = 2,400,000 + exponential_lookup(draw)   (mean extra 400,000, capped at 8,000,000 total)
```

The exponential draw uses an inverse-CDF lookup table (integer, like the sigmoid).

| Circuit | `pit_lane_us` | Under SC | Under VSC |
|---|---|---|---|
| Monza-like | 22,500,000 | × 500‰ | × 650‰ |
| Silverstone-like | 20,000,000 | × 500‰ | × 650‰ |
| Monaco-like | 19,500,000 | × 500‰ | × 650‰ |

A stop resets tyre age and appends a `PitStop` to the driver's singly linked list.

## 4a. Pit-stop decisions

Every car plans its race with the same strategy engine the Strategy Lab uses. At the start each car takes the best plan 70 % of the time, the second 20 % and the third 10 % (drawn from its own random stream), so the field does not all stop on the same lap. Cars re-plan from their current state when a safety car, VSC or weather change is declared.

## 5. Neutralisations

- Per-lap incident probability 1.2% (120 per 10,000); an incident becomes a safety car 45% of the time, otherwise a VSC.
- Safety car: 3–5 laps, no overtaking. The queue leader runs at 160 % of its lap time; cars further back keep racing pace until they are 0.8 s behind the car ahead, so the field compresses over a lap or two rather than instantly.
- VSC: 1–3 laps, gaps frozen proportionally.
- Each SC/VSC (and each weather change) makes every running car re-plan immediately with the strategy search (`replan_all`); plan changes appear in the event log.

## 6. Weather

Three-state Markov chain evaluated each lap, probabilities in parts per 10,000:

| From \ To | Dry | Damp | Wet |
|---|---|---|---|
| Dry | 9,700 | 300 | 0 |
| Damp | 1,000 | 8,200 | 800 |
| Wet | 0 | 1,500 | 8,500 |

`weather_penalty_us` on dry compounds: Damp +3,000,000 (soft +2,500,000); Wet +9,000,000, and incident probability × 3. Intermediate/wet tyres are an optional extension; until then rain is a demonstration lever and the UI says so.

## 7. Retirements

Per-lap mechanical retirement probability 0.15% per car. In the wet, a car that has attempted at least one overtake carries an extra 0.2% per lap (contact risk; `WET_CONTACT_PER_10000`). Retirement unlinks the car from the standings list in O(1) and triggers a safety car with probability 30%.

## 8. Randomness and determinism

- Generator: PCG32 (integer only), seeded from the user seed through SplitMix64.
- Separate streams for pace, overtaking, incidents, weather, pit crew, strategy choice and retirements, so turning one feature off does not change the others' draws. A test checks that safety cars are identical with retirements on or off, up to the first retirement. (Until the Phase 9 review, retirements shared the incident stream; that is fixed.)
- No floating point in the engine (§0), and nothing read from the environment during simulation. The clock is read only to report how long a strategy search took (`elapsed_ns`); it never affects a result.
- **Verified, not assumed:** `scripts/equivalence.mjs` runs full races (3 circuits × 20 seeds) natively with gcc and with clang and in WebAssembly under Node, and compares the complete event logs byte for byte (120/120 identical). The Phase 0 spike also compared WASM in headless Chrome; see `spikes/c17-toolchain/results/`.

## 9. Strategy evaluation model

Predicted race time for a candidate strategy uses the deterministic part of §1 (noise, traffic and incidents at expected values):

```
T(strategy) = Σ_stints Σ_laps [ base + compound_offset + weather_penalty + tyre_wear + fuel + driver_offset ]
            + Σ_stops [ pit_lane + expected_stationary ]
```

**Lower bound for branch-and-bound** on the remaining laps: every remaining lap at the fastest compound offset, zero tyre wear, the actual fuel effect, and no further stops. It never overestimates, so pruning a branch whose partial time + bound is not better than the K-th best kept strategy cannot remove a strategy that belongs in the top K *on the explored grid*.

**Rules:** at least two different dry compounds in a dry race; every fresh stint from 5 laps (the tyres already fitted mid-race may run any number of further laps from 1) up to cliff + 6 laps; a stop limit set by the caller (the Strategy Lab allows 1 to 4, default 3; cars in the race plan with at most 2 more stops and never more than 3 in total); pit laps on a grid of step *g* (Strategy Lab default 2 laps, in-race 1).

**What results mean:** see ARCHITECTURE.md §6.3. The engine reports "Exhaustive within constraints" or "Budget-limited — best found", never "optimal".

## 10. Limitations (shown on the Docs page)

No tyre temperature, track evolution, DRS zones, team orders, blue flags, slipstream, car setup or driver fatigue. Overtaking is a probability, not a physical model. Noise is approximately, not exactly, normal. Circuits are simplified approximate traces of real venues. The strategy result depends on the grid, stop limit and model. Nothing here predicts a real race.
