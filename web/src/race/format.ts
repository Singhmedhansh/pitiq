// Display formatting only. All values come from the engine in microseconds.
export function formatLapTime(us: number): string {
  if (us <= 0) return '—';
  const ms = Math.round(us / 1000);
  const minutes = Math.floor(ms / 60000);
  const seconds = Math.floor((ms % 60000) / 1000);
  const thousandths = ms % 1000;
  return minutes > 0
    ? `${minutes}:${String(seconds).padStart(2, '0')}.${String(thousandths).padStart(3, '0')}`
    : `${seconds}.${String(thousandths).padStart(3, '0')}`;
}
export function formatRaceClock(us: number): string {
  const totalSeconds = Math.floor(us / 1e6);
  const h = Math.floor(totalSeconds / 3600);
  const m = Math.floor((totalSeconds % 3600) / 60);
  const s = totalSeconds % 60;
  return `${h > 0 ? `${h}:` : ''}${String(m).padStart(h > 0 ? 2 : 1, '0')}:${String(s).padStart(2, '0')}`;
}
export function formatGap(us: number, lapsDown = 0): string {
  if (lapsDown > 0) return `+${lapsDown} lap${lapsDown > 1 ? 's' : ''}`;
  if (us < 0) return '—';
  if (us === 0) return 'Leader';
  return `+${(us / 1e6).toFixed(3)}`;
}
export function formatSeconds(us: number, digits = 3): string {
  return `${(us / 1e6).toFixed(digits)} s`;
}
export function formatDuration(ns: number): string {
  if (ns < 1e3) return `${ns.toFixed(0)} ns`;
  if (ns < 1e6) return `${(ns / 1e3).toFixed(ns < 1e4 ? 2 : 1)} µs`;
  if (ns < 1e9) return `${(ns / 1e6).toFixed(ns < 1e7 ? 2 : 1)} ms`;
  return `${(ns / 1e9).toFixed(2)} s`;
}
export function formatCount(value: number): string {
  return value.toLocaleString('en-GB');
}
export const WEATHER = ['Dry', 'Damp', 'Wet'];
export const FLAG = ['Green', 'VSC', 'Safety car'];
export const COMPOUND_FROM_INDEX = ['soft', 'medium', 'hard'] as const;
