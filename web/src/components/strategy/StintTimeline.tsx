import type { StrategyStint } from '@/engine/types';
import { COMPOUND_LETTER } from '@/engine/types';

/** One horizontal bar per plan: each stint coloured by compound, pit laps marked. */
export function StintTimeline({ stints, totalLaps, startLap = 0, label }: { stints: StrategyStint[]; totalLaps: number; startLap?: number; label?: string }) {
  return (
    <div className="stint-timeline" role="img" aria-label={label ?? stints.map((s) => `${s.compound} laps ${s.fromLap + 1} to ${s.toLap}`).join(', ')}>
      {startLap > 0 && <div className="stint done" style={{ flexGrow: startLap }} title={`Laps 1–${startLap} already run`} />}
      {stints.map((s, i) => (
        <div key={i} className={`stint ${s.compound}`} style={{ flexGrow: s.toLap - s.fromLap }} title={`${s.compound}: laps ${s.fromLap + 1}–${s.toLap}`}>
          <span className="stint-letter">{COMPOUND_LETTER[s.compound]}</span>
          {i < stints.length - 1 && <span className="pit-mark">L{s.toLap}</span>}
        </div>
      ))}
      <span className="sr-only">{totalLaps} laps</span>
    </div>
  );
}
