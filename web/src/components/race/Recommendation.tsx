'use client';
import { useEffect, useRef, useState } from 'react';
import { strategyClient } from '@/engine/client';
import type { RaceConfigJson, StrategyResultJson } from '@/engine/types';
import type { ReplayInfo } from '@/engine/replay';
import { useRace } from '@/race/RaceProvider';
import { CompoundBadge } from '@/components/Compound';
import { formatSeconds } from '@/race/format';

const TRIGGERS = new Set(['safety_car', 'vsc', 'weather', 'pit', 'retirement']);

export function statusLabel(status: string): string {
  if (status === 'exhaustive_within_constraints') return 'Exhaustive within constraints';
  if (status === 'budget_limited_best_found') return 'Budget-limited: best found';
  return status;
}

/** Pit-wall call for the selected car, computed by the C strategy search in its own worker. */
export function Recommendation({ config }: { config: RaceConfigJson }) {
  const { selectedCar, frame, log, setup, call } = useRace();
  const [result, setResult] = useState<StrategyResultJson | null>(null);
  const [state, setState] = useState<'idle' | 'running' | 'error'>('idle');
  const [message, setMessage] = useState('');
  const lastKey = useRef('');
  const request = useRef(0);                      // newest search; older answers are ignored
  const frameRef = useRef(frame);
  frameRef.current = frame;
  const lastLog = log[log.length - 1];
  // Recompute when the car changes, every 5 laps, or after a significant race event.
  const trigger = lastLog && TRIGGERS.has(lastLog.kind) ? lastLog.index : 0;
  const key = `${selectedCar}:${Math.floor((frame?.leaderLaps ?? 0) / 5)}:${trigger}:${setup.seed}:${setup.circuitId}`;
  const [shownFor, setShownFor] = useState(-1);   // car the displayed result belongs to

  // Depends on the key only, not on every animation frame: a frame update must
  // not cancel a search that is still running (it used to, and the panel then
  // stayed on "Searching…" on slower machines).
  useEffect(() => {
    const current = frameRef.current;
    if (!current || current.finished || key === lastKey.current) return;
    lastKey.current = key;
    const mine = ++request.current;
    const car = selectedCar;
    setState('running');
    (async () => {
      const info = await call<ReplayInfo>('replayInfo');
      const client = strategyClient();
      await client.call('init');
      const response = await client.call<{ cancelled: boolean; result?: StrategyResultJson }>('search', [{
        ...info, carId: car, maxStops: 2, lapStep: 1, topK: 3, budget: 400000, displayNodes: 0, useBound: true,
      }]);
      if (mine !== request.current) return;       // a newer search has been started
      if (response.cancelled || !response.result) { setState('idle'); return; }
      setResult(response.result);
      setShownFor(car);
      setState('idle');
    })().catch((error: Error) => { if (mine === request.current) { setState('error'); setMessage(error.message); } });
  }, [key, selectedCar, call]);

  const driver = config.drivers[selectedCar];
  const best = shownFor === selectedCar ? result?.strategies[0] : undefined;
  const nextStop = best && best.stints.length > 1 ? best.stints[0] : null;
  const apply = async () => {
    if (!best) return;
    const pairs = best.stints.flatMap((s) => [['soft', 'medium', 'hard'].indexOf(s.compound), s.toLap]);
    const ok = await call<boolean>('applyPlan', [selectedCar, pairs]);
    setMessage(ok ? `Plan sent to ${driver.code}.` : 'The race has moved on; run the search again.');
  };
  return (
    <section className="panel recommendation" aria-label="Pit recommendation">
      <div className="panel-head">
        <h2>Pit call: {driver.code}</h2>
        <span className="aside">{state === 'running' ? 'Searching…' : result ? statusLabel(result.status) : ''}</span>
      </div>
      <div className="panel-body">
        {state === 'error' && <p className="note">{message}</p>}
        {!best && state !== 'error' && <p className="note">Running the strategy search…</p>}
        {best && (
          <>
            <p className="call">
              {nextStop ? <>Box at the end of <strong>lap {nextStop.toLap}</strong> for <CompoundBadge compound={best.stints[1].compound} /> {best.stints[1].compound}</>
                : <>Stay out to the finish</>}
            </p>
            <ol className="plan-steps">
              {best.stints.map((s, i) => <li key={i}><CompoundBadge compound={s.compound} /> laps {s.fromLap + 1}–{s.toLap}</li>)}
            </ol>
            <p className="note">
              {result!.strategiesEvaluated.toLocaleString('en-GB')} strategies evaluated, {(result!.rejected.total ?? 0).toLocaleString('en-GB')} rejected,
              {' '}{(result!.elapsedNs / 1e6).toFixed(1)} ms. Next best is {formatSeconds((result!.strategies[1]?.predictedUs ?? best.predictedUs) - best.predictedUs, 2)} slower (model prediction).
            </p>
            <button className="button" onClick={apply}>Apply to {driver.code}</button>
            {message && <p className="note" role="status">{message}</p>}
          </>
        )}
      </div>
    </section>
  );
}
