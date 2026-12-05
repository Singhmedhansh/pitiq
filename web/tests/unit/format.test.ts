import { describe, expect, it } from 'vitest';
import { formatGap, formatLapTime, formatRaceClock } from '@/race/format';
import { formatNs } from '@/components/perf/bench';

describe('display formatting', () => {
  it('formats lap times from microseconds', () => {
    expect(formatLapTime(83_452_000)).toBe('1:23.452');
    expect(formatLapTime(35_140_400)).toBe('35.140');
    expect(formatLapTime(0)).toBe('—');
  });
  it('formats the race clock', () => {
    expect(formatRaceClock(836_215_000)).toBe('13:56');
    expect(formatRaceClock(4_442_411_000)).toBe('1:14:02');
  });
  it('formats gaps, including lapped cars', () => {
    expect(formatGap(1_998_000)).toBe('+1.998');
    expect(formatGap(0)).toBe('Leader');
    expect(formatGap(5_000_000, 2)).toBe('+2 laps');
  });
  it('formats benchmark durations with three significant figures', () => {
    expect(formatNs(410_017)).toBe('410 µs');
    expect(formatNs(41_766_161)).toBe('41.8 ms');
    expect(formatNs(900)).toBe('900 ns');
  });
});
