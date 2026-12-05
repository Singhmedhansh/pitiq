# Independent reference: recomputes the spike result without the C code.
import json
M = (1 << 64) - 1
class Pcg32:
    def __init__(s, seed, stream):
        s.state, s.inc = 0, ((stream << 1) | 1) & M
        s.next(); s.state = (s.state + seed) & M; s.next()
    def next(s):
        old = s.state; s.state = (old * 6364136223846793005 + s.inc) & M
        x = (((old >> 18) ^ old) >> 27) & 0xFFFFFFFF; r = old >> 59
        return ((x >> r) | (x << ((-r) & 31))) & 0xFFFFFFFF
    def below(s, b):
        t = ((1 << 32) - b) % b
        while True:
            v = s.next()
            if v >= t: return v % b
rng = Pcg32(2026, 99); values = [rng.below(100000) for _ in range(1000)]
lst = list(values)
for v in values:
    if v % 3 == 0 and v in lst: lst.remove(v)
h = 2166136261
for v in lst:
    for b in range(4): h ^= (v >> (8 * b)) & 0xFF; h = (h * 16777619) & 0xFFFFFFFF
rng = Pcg32(2026, 7); total = 0
for lap in range(53):
    total += 81000 + (45000 * lap + 1000 * lap * lap) // 1000 + (100 - (100 * lap) // 53) * 30 + rng.below(301) - 150
first = Pcg32(2026, 1).next()
got = json.load(open('results/03-native-gcc.json'))
exp = dict(list_size=len(lst), list_sum=sum(lst), list_checksum=h, race_time_ms=total, rng_first=first)
for k, v in exp.items():
    print(f"{'MATCH' if got[k] == v else 'MISMATCH':8} {k}: reference={v} engine={got[k]}")
