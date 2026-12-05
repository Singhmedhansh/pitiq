'use client';
import { useEffect, useMemo, useRef, useState } from 'react';
import { strategyClient } from '@/engine/client';
import type { StrategyResultJson } from '@/engine/types';
import type { ReplayInfo } from '@/engine/replay';
import { useRace } from '@/race/RaceProvider';
import { RaceStrip } from '@/components/RaceStrip';
import { EngineError } from '@/components/EngineError';
import { StintTimeline } from '@/components/strategy/StintTimeline';
import { DecisionTree } from '@/components/strategy/DecisionTree';
import { PlanEditor } from '@/components/strategy/PlanEditor';
import { statusLabel } from '@/components/race/Recommendation';
import { formatCount, formatRaceClock, formatSeconds, WEATHER } from '@/race/format';

interface Params { maxStops: number; lapStep: number; topK: number; budget: number; useBound: boolean }

const REJECT_LABELS: Record<string, string> = {
  stint_too_long: 'Tyre past its limit', stint_too_short: 'Stint too short', single_compound: 'Only one dry compound', bound: 'Pruned by the bound',
};

export default function StrategyLabPage() {
  const { status, error, frame, config, selectedCar, selectCar, call } = useRace();
  const [params, setParams] = useState<Params>({ maxStops: 3, lapStep: 2, topK: 5, budget: 500000, useBound: true });
  const [result, setResult] = useState<StrategyResultJson | null>(null);
  const [state, setState] = useState<'idle' | 'running' | 'error'>('idle');
  const [progress, setProgress] = useState(0);
  const [message, setMessage] = useState('');

  const runId = useRef(0);                          // newest run; older answers are ignored
  const [resultCar, setResultCar] = useState(-1);   // the car `result` was computed for
  const run = async () => {
    const mine = ++runId.current;
    const car = selectedCar;
    setState('running');
    setProgress(0);
    setMessage('');
    try {
      const info = await call<ReplayInfo>('replayInfo');
      const client = strategyClient();
      await client.call('init');
      const response = await client.call<{ cancelled: boolean; result?: StrategyResultJson }>('search', [{
        ...info, carId: car, ...params, displayNodes: 300,
      }], (p) => { if (mine === runId.current) setProgress((p as { nodesGenerated: number }).nodesGenerated); });
      if (mine !== runId.current) return;             // superseded: leave the newer run's state alone
      if (!response.cancelled && response.result) {
        setResult(response.result);
        setResultCar(car);
      }
      setState('idle');
    } catch (e) {
      if (mine !== runId.current) return;
      setState('error');
      setMessage((e as Error).message);
    }
  };
  // Run once when the page opens and whenever another driver is chosen.
  useEffect(() => { if (frame && status === 'ready') run(); }, [selectedCar, status]); // eslint-disable-line react-hooks/exhaustive-deps

  // A result is shown only for the car it was computed for (never under another driver's name).
  const shown = resultCar === selectedCar ? result : null;
  const best = shown?.strategies[0];
  const seed = useMemo(() => (best ? { stints: best.stints } : null), [best]);
  const driver = config?.drivers[selectedCar];
  const update = (patch: Partial<Params>) => setParams((p) => ({ ...p, ...patch }));
  const c = shown?.constraints;
  const rejectedEntries = shown ? Object.entries(shown.rejected).filter(([k]) => k !== 'total') : [];
  const rejectedMax = Math.max(1, ...rejectedEntries.map(([, v]) => v));

  return (
    <>
      <RaceStrip />
      <div className="page strategy-page">
        <div className="page-head">
          <div>
            <h1>Strategy Lab</h1>
            <p>Searches every pit plan for one car from the race&apos;s current state, using an N-ary decision tree, a stack and branch-and-bound in C.</p>
          </div>
        </div>
        {status === 'error' && <EngineError message={error} />}
        {config && frame && (
          <div className="strategy-layout">
            <section className="panel controls-panel" aria-label="Search settings">
              <div className="panel-head"><h2>Search settings</h2></div>
              <div className="panel-body form-grid">
                <label className="field">Car
                  <select value={selectedCar} onChange={(e) => selectCar(Number(e.target.value))}>
                    {frame.cars.filter((car) => car.status === 0).map((car) => (
                      <option key={car.id} value={car.id}>P{car.position} {config.drivers[car.id].code}: {config.drivers[car.id].name}</option>
                    ))}
                  </select>
                </label>
                <label className="field">Most stops from now
                  <select value={params.maxStops} onChange={(e) => update({ maxStops: Number(e.target.value) })}>
                    {[1, 2, 3, 4].map((n) => <option key={n} value={n}>{n}</option>)}
                  </select>
                </label>
                <label className="field">Pit-lap grid
                  <select value={params.lapStep} onChange={(e) => update({ lapStep: Number(e.target.value) })}>
                    {[1, 2, 3, 5].map((n) => <option key={n} value={n}>every {n} lap{n > 1 ? 's' : ''}</option>)}
                  </select>
                </label>
                <label className="field">Keep the best (K)
                  <select value={params.topK} onChange={(e) => update({ topK: Number(e.target.value) })}>
                    {[3, 5, 10].map((n) => <option key={n} value={n}>{n}</option>)}
                  </select>
                </label>
                <label className="field">Node budget
                  <select value={params.budget} onChange={(e) => update({ budget: Number(e.target.value) })}>
                    {[2000, 20000, 500000, 5000000].map((n) => <option key={n} value={n}>{formatCount(n)}</option>)}
                  </select>
                </label>
                <label className="check"><input type="checkbox" checked={params.useBound} onChange={(e) => update({ useBound: e.target.checked })} />Branch and bound</label>
                <button className="button primary" onClick={run} disabled={state === 'running'}>{state === 'running' ? `Searching… ${formatCount(progress)} nodes` : 'Run search'}</button>
                {message && <p className="note" role="alert">{message}</p>}
                {c && (
                  <p className="note">From lap {c.lapsDone} of {c.laps}; track {c.weather}{c.twoCompoundRule ? '; two dry compounds required' : '; compound rule suspended (not dry)'}; pit loss {formatSeconds(c.pitLossUs, 1)}{c.discountUntilLap >= 0 ? `, ${formatSeconds(c.pitLossDiscountedUs, 1)} this lap (neutralised)` : ''}. Model predictions, not real F1 data.</p>
                )}
              </div>
            </section>

            <section className="panel results-panel" aria-label="Recommended and alternative strategies">
              <div className="panel-head">
                <h2>{driver ? `Plans for ${driver.code}` : 'Plans'}</h2>
                {shown && <span className={`tag ${shown.status === 'exhaustive_within_constraints' ? 'live' : 'demo'}`}>{statusLabel(shown.status)}</span>}
              </div>
              <div className="panel-body">
                {!shown && <p className="note">{state === 'running' ? 'Searching…' : 'No shown yet.'}</p>}
                {shown && best && (
                  <>
                    <ol className="plan-list">
                      {shown.strategies.map((s) => (
                        <li key={s.rank} className={s.rank === 1 ? 'best' : ''}>
                          <div className="plan-meta">
                            <span className="rank">{s.rank === 1 ? 'Recommended' : `#${s.rank}`}</span>
                            <span className="num">{formatRaceClock(s.predictedUs)}</span>
                            <span className="num muted">{s.rank === 1 ? `${s.stops} stop${s.stops === 1 ? '' : 's'}` : `+${((s.predictedUs - best.predictedUs) / 1e6).toFixed(2)} s`}</span>
                          </div>
                          <StintTimeline stints={s.stints} totalLaps={shown.constraints.laps} startLap={shown.constraints.lapsDone} />
                        </li>
                      ))}
                      <li className="baseline">
                        <div className="plan-meta">
                          <span className="rank">Fixed rule</span>
                          <span className="num">{formatRaceClock(shown.baseline.predictedUs)}</span>
                          <span className="num muted">{shown.baseline.predictedUs > 0 ? `+${((shown.baseline.predictedUs - best.predictedUs) / 1e6).toFixed(2)} s` : 'no legal fixed plan from here'}</span>
                        </div>
                        <StintTimeline stints={shown.baseline.stints} totalLaps={shown.constraints.laps} startLap={shown.constraints.lapsDone} />
                      </li>
                    </ol>
                    <p className="explanation">{explain(shown, driver?.code ?? '')}</p>
                  </>
                )}
              </div>
            </section>

            <section className="panel stats-panel" aria-label="Search statistics">
              <div className="panel-head"><h2>What the search did</h2></div>
              <div className="panel-body">
                {shown ? (
                  <>
                    <dl className="stats compact">
                      <div><dt>Nodes generated</dt><dd>{formatCount(shown.nodesGenerated)}</dd></div>
                      <div><dt>Expanded</dt><dd>{formatCount(shown.nodesExpanded)}</dd></div>
                      <div><dt>Strategies evaluated</dt><dd>{formatCount(shown.strategiesEvaluated)}</dd></div>
                      <div><dt>Rejected</dt><dd>{formatCount(shown.rejected.total ?? 0)}</dd></div>
                      <div><dt>Peak stack depth</dt><dd>{formatCount(shown.peakStack)}</dd></div>
                      <div><dt>Top-K heap comparisons</dt><dd>{formatCount(shown.heapComparisons)}</dd></div>
                      <div><dt>C execution time</dt><dd>{(shown.elapsedNs / 1e6).toFixed(2)} ms</dd></div>
                      <div><dt>Budget</dt><dd>{formatCount(shown.nodeBudget)}</dd></div>
                    </dl>
                    <h3 className="sub">Rejections by reason</h3>
                    <ul className="bars">
                      {rejectedEntries.map(([k, v]) => (
                        <li key={k}><span className="bar-label">{REJECT_LABELS[k] ?? k}</span><span className="bar"><span style={{ width: `${(v / rejectedMax) * 100}%` }} /></span><span className="num">{formatCount(v)}</span></li>
                      ))}
                    </ul>
                    <p className="note">Execution time is measured inside WebAssembly with the browser clock; it is not the same thing as how good the strategy is.</p>
                  </>
                ) : <p className="note">Statistics appear after a search.</p>}
              </div>
            </section>

            <section className="panel editor-panel" aria-label="Edit a plan">
              <div className="panel-head"><h2>Try your own plan</h2><span className="aside">Every edit is pushed on the undo stack</span></div>
              <div className="panel-body">
                {shown && <PlanEditor carId={selectedCar} totalLaps={shown.constraints.laps} startLap={shown.constraints.lapsDone}
                  startAge={frame.cars.find((car) => car.id === selectedCar)?.tyreAge ?? 0} seed={seed} bestUs={best?.predictedUs ?? null} />}
              </div>
            </section>

            <section className="panel tree-panel" aria-label="Strategy decision tree">
              <div className="panel-head"><h2>Decision tree</h2><span className="aside">First 300 nodes the depth-first search explored, plus the paths to the kept plans</span></div>
              <div className="panel-body">
                {shown?.tree ? <DecisionTree nodes={shown.tree.nodes} traversals={shown.traversals} truncated={shown.tree.truncated} /> : <p className="note">The tree appears after a search.</p>}
              </div>
            </section>
          </div>
        )}
      </div>
    </>
  );
}

function explain(result: StrategyResultJson, code: string): string {
  const best = result.strategies[0];
  const second = result.strategies[1];
  const stops = best.stints.slice(0, -1).map((s, i) => `lap ${s.toLap} for ${best.stints[i + 1].compound}s`);
  const plan = stops.length ? `pit on ${stops.join(', then ')}` : 'stay out to the flag';
  const margin = second ? ` It beats the next option by ${((second.predictedUs - best.predictedUs) / 1e6).toFixed(2)} s.` : '';
  const baseline = result.baseline.predictedUs > 0 ? ` The fixed-rule baseline (fewest legal equal stints) would be ${((result.baseline.predictedUs - best.predictedUs) / 1e6).toFixed(1)} s slower.` : '';
  const scope = result.status === 'exhaustive_within_constraints'
    ? `Every plan on this grid (at most ${result.constraints.maxStops} stops, pit laps every ${result.constraints.lapStep}) was either evaluated or provably slower, so this is the best on that grid and model, not necessarily outside it.`
    : `The node budget ran out first, so this is the best plan found; a better one may exist on the grid.`;
  return `For ${code}: ${plan}.${margin}${baseline} ${scope} Weather is assumed to stay ${WEATHER.map((w) => w.toLowerCase()).includes(result.constraints.weather) ? result.constraints.weather : 'as it is'}.`;
}
