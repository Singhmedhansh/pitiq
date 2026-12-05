'use client';
import { Fragment, useEffect, useRef, useState } from 'react';
import { benchClient } from '@/engine/client';
import { BenchChart } from '@/components/perf/BenchChart';
import { formatNs, opsOf, type BenchCaseInfo, type BenchRow } from '@/components/perf/bench';

interface Environment { timerResolutionNs: number; crossOriginIsolated: boolean; hardwareConcurrency: number; userAgent: string }
type Mode = 'quick' | 'full';
const SETTINGS: Record<Mode, { samples: number; warmups: number; minSampleMs: number }> = {
  quick: { samples: 7, warmups: 2, minSampleMs: 2 },
  full: { samples: 21, warmups: 5, minSampleMs: 10 },
};

export default function PerformancePage() {
  const [env, setEnv] = useState<Environment | null>(null);
  const [failed, setFailed] = useState<string | null>(null);
  const [mode, setMode] = useState<Mode>('quick');
  const [cases, setCases] = useState<BenchCaseInfo[]>([]);
  const [results, setResults] = useState<Record<string, BenchRow[]>>({});
  const [running, setRunning] = useState<string | null>(null);
  const [startedAt, setStartedAt] = useState<string | null>(null);
  const cancel = useRef(false);

  useEffect(() => {
    benchClient().call<Environment>('init').then(setEnv).catch((e) => setFailed(String(e)));
  }, []);
  useEffect(() => {
    if (!env) return;
    benchClient().call<BenchCaseInfo[]>('describe', [mode === 'quick']).then(setCases).catch((e) => setFailed(String(e)));
  }, [env, mode]);
  // Leaving the page stops the run after the size being measured.
  useEffect(() => () => { cancel.current = true; }, []);

  const run = async (only?: number) => {
    cancel.current = false;
    setStartedAt(new Date().toISOString());
    const s = SETTINGS[mode];
    const targets = only === undefined ? cases.map((_, i) => i) : [only];
    setResults((r) => { const next = { ...r }; targets.forEach((i) => { next[cases[i].key] = []; }); return next; });
    for (const c of targets) {
      for (let size = 0; size < cases[c].sizes.length; size++) {
        if (cancel.current) { setRunning(null); return; }
        setRunning(`${cases[c].title}, ${cases[c].sizeLabel} ${cases[c].sizes[size]}`);
        let row: BenchRow | null = null;
        try {
          row = await benchClient().call<BenchRow | null>('run', [c, size, s.samples, s.warmups, s.minSampleMs, mode === 'quick']);
        } catch (e) {
          setFailed(String(e));
          setRunning(null);
          return;
        }
        if (cancel.current) { setRunning(null); return; }
        if (row) setResults((r) => ({ ...r, [cases[c].key]: [...(r[cases[c].key] ?? []), row] }));
      }
    }
    setRunning(null);
  };

  const download = () => {
    const payload = { tool: 'PitIQ benchmark harness (C17 compiled to WebAssembly)', startedAt, mode, settings: SETTINGS[mode], environment: env, cases, results };
    const url = URL.createObjectURL(new Blob([JSON.stringify(payload, null, 2)], { type: 'application/json' }));
    const a = document.createElement('a');
    a.href = url; a.download = `pitiq-benchmarks-${mode}.json`; a.click();
    URL.revokeObjectURL(url);
  };
  const hasResults = Object.values(results).some((r) => r.length > 0);

  return (
    <div className="page perf-page">
      <div className="page-head">
        <div>
          <h1>Performance Analytics</h1>
          <p className="lede">Six pairs of data structures, each solving one job from the race. The C benchmark harness runs here, in your browser, inside WebAssembly. Nothing on this page is pre-recorded: press Run and the numbers are measured now, on this machine.</p>
        </div>
        <div className="perf-actions">
          <div className="segmented" role="group" aria-label="Benchmark size">
            <button aria-pressed={mode === 'quick'} onClick={() => setMode('quick')} disabled={!!running}>Quick</button>
            <button aria-pressed={mode === 'full'} onClick={() => setMode('full')} disabled={!!running}>Full</button>
          </div>
          {running ? <button className="button" onClick={() => { cancel.current = true; }}>Stop after this size</button>
            : <button className="button primary" onClick={() => run()} disabled={!env || cases.length === 0}>Run all benchmarks</button>}
          <button className="button" onClick={download} disabled={!hasResults || !!running}>Download results (JSON)</button>
        </div>
      </div>

      {failed && <p className="error-note" role="alert">The benchmark worker could not start: {failed}</p>}
      <p className="run-status" aria-live="polite">{running ? `Measuring: ${running}…` : hasResults ? `Finished. Measured ${startedAt ? new Date(startedAt).toLocaleTimeString() : ''}.` : 'Not run yet.'}</p>

      <div className="perf-layout">
        <div className="perf-cases">
          {cases.map((c, index) => {
            const rows = results[c.key] ?? [];
            const first = rows[0];
            return (
              <section key={c.key} className="panel bench-case" aria-labelledby={`case-${c.key}`}>
                <div className="panel-head">
                  <h2 id={`case-${c.key}`}>{c.title}</h2>
                  <button className="button small" onClick={() => run(index)} disabled={!!running}>Run this one</button>
                </div>
                <div className="panel-body">
                  <dl className="complexity-pair" aria-label="Legend and expected complexity">
                    <div><dt><span className="swatch a" />A: {first?.a.label ?? 'simpler structure'}</dt><dd>{c.complexityA}</dd></div>
                    <div><dt><span className="swatch b" />B: {first?.b.label ?? 'chosen structure'}</dt><dd>{c.complexityB}</dd></div>
                  </dl>
                  {rows.length === 0 ? <p className="note">Sizes to measure: {c.sizes.map((s) => (c.key === 'strategy' ? ['Monza', 'Silverstone', 'Monaco'][s] ?? s : s.toLocaleString('en-GB'))).join(', ')} ({c.sizeLabel}).</p> : (
                    <>
                      <BenchChart rows={rows} labels={[`A: ${first.a.label}`, `B: ${first.b.label}`]} sizeLabel={c.sizeLabel} />
                      <div className="table-scroll">
                        <table className="data bench-table">
                          <thead><tr><th>{c.sizeLabel}</th><th></th><th>Median per run</th><th>IQR</th><th>Operations</th><th>Allocations</th><th>A ÷ B</th></tr></thead>
                          <tbody>
                            {rows.map((r) => (
                              <Fragment key={r.size}>
                                {(['a', 'b'] as const).map((k) => (
                                  <tr key={k} className={k === 'b' ? 'second' : ''}>
                                    {k === 'a' && <td rowSpan={2} className="num">{r.circuit ?? r.size.toLocaleString('en-GB')}</td>}
                                    <td>{k.toUpperCase()}</td>
                                    <td className="num">{formatNs(r[k].medianNs)}</td>
                                    <td className="num">{formatNs(r[k].q1Ns)}–{formatNs(r[k].q3Ns)}</td>
                                    <td className="num">{opsOf(r[k]).toLocaleString('en-GB')}</td>
                                    <td className="num">{r[k].allocationsPerRun.toLocaleString('en-GB')}</td>
                                    {k === 'a' && <td rowSpan={2} className="num">{ratio(r.a.medianNs, r.b.medianNs)}</td>}
                                  </tr>
                                ))}
                              </Fragment>
                            ))}
                          </tbody>
                        </table>
                      </div>
                      <CaseFacts rows={rows} />
                    </>
                  )}
                </div>
              </section>
            );
          })}
        </div>

        <aside className="perf-side">
          <section className="panel">
            <div className="panel-head"><h2>This browser</h2></div>
            <div className="panel-body">
              {env ? (
                <dl className="stats compact env">
                  <div><dt>Clock resolution</dt><dd>{env.timerResolutionNs >= 1e6 ? `${env.timerResolutionNs / 1e6} ms` : `${(env.timerResolutionNs / 1e3).toFixed(1)} µs`}</dd></div>
                  <div><dt>Cross-origin isolated</dt><dd>{env.crossOriginIsolated ? 'Yes (finer timer)' : 'No (coarser timer)'}</dd></div>
                  <div><dt>Logical cores</dt><dd>{env.hardwareConcurrency}</dd></div>
                </dl>
              ) : <p className="note">Starting the benchmark worker…</p>}
              <p className="note">Browsers deliberately coarsen timers. Each sample repeats the operation until it lasts at least {SETTINGS[mode].minSampleMs} ms, so the clock&apos;s resolution is a small fraction of every sample.</p>
            </div>
          </section>
          <section className="panel">
            <div className="panel-head"><h2>Method</h2></div>
            <div className="panel-body methodology">
              <ol>
                <li>Inputs are generated from a fixed seed, so A and B see identical data. Where both answer the same question (every case but pit strategy, where the plans are meant to differ) the answers are compared and any mismatch is reported.</li>
                <li>{SETTINGS[mode].warmups} warm-up runs are discarded.</li>
                <li>{SETTINGS[mode].samples} samples are taken; each repeats the run enough times to last at least {SETTINGS[mode].minSampleMs} ms, then divides.</li>
                <li>Samples are sorted with the engine&apos;s own heap sort; the median and interquartile range (25th–75th percentile) are reported, never the mean or the best.</li>
                <li>Operation counts (comparisons, node visits, element moves, probes) are counted exactly by the C code and do not depend on the machine.</li>
                <li>Allocations are counted by the engine&apos;s allocator wrapper; any memory still held after a case is reported as a leak.</li>
              </ol>
              <p className="note">Times depend on this device, the browser, other open tabs and power settings. Compare A with B within one run; don&apos;t compare runs from different machines. The native build has the same harness: <code>pitiq&gt; bench</code>.</p>
            </div>
          </section>
        </aside>
      </div>
    </div>
  );
}

function CaseFacts({ rows }: { rows: BenchRow[] }) {
  const last = rows[rows.length - 1];
  const facts: string[] = [];
  if (rows.some((r) => r.sameAnswers === false)) facts.push('Warning: A and B returned different answers.');
  else if (rows.every((r) => r.sameAnswers !== undefined)) facts.push('A and B returned the same answer at every size.');
  if (last.heightA !== undefined) facts.push(`Tree height at ${last.size.toLocaleString('en-GB')} laps: BST ${last.heightA}, AVL ${last.heightB}.`);
  if (last.insertA && last.insertB) facts.push(`Building the index: BST ${formatNs(last.insertA.medianNs)}, AVL ${formatNs(last.insertB.medianNs)} (AVL pays for ${last.insertB.ops.rotations.toLocaleString('en-GB')} rotations).`);
  if (last.loadFactorPermille !== undefined) facts.push(`Hash table load factor ${(last.loadFactorPermille / 1000).toFixed(2)}, longest chain ${last.longestChain}.`);
  if (last.compactions !== undefined) facts.push(`The linear queue had to shift its items ${last.compactions.toLocaleString('en-GB')} times at capacity ${last.size.toLocaleString('en-GB')}.`);
  for (const r of rows) {
    if (r.predictedGainUs === null) {
      facts.push(`${r.circuit}: a plan broke a rule, so no gain is reported.`);
    } else if (r.predictedGainUs !== undefined) {
      const status = r.searchStatus === 'exhaustive_within_constraints' ? 'exhaustive within constraints' : 'budget-limited, best found';
      facts.push(`${r.circuit}: the search's plan (${r.bestPlan}) is predicted ${(r.predictedGainUs / 1e6).toFixed(3)} s faster than the fixed rule (${r.fixedPlan}); ${r.nodesGenerated?.toLocaleString('en-GB')} nodes, ${status}.`);
    }
  }
  if (rows.some((r) => r.leakedAllocations !== 0)) facts.push('Warning: allocations were not all freed.');
  return <ul className="case-facts">{facts.map((f) => <li key={f}>{f}</li>)}</ul>;
}

/** A ÷ B as a readable factor; far below 1 it is shown as how many times slower B is. */
function ratio(a: number, b: number): string {
  if (a <= 0 || b <= 0) return '—';
  const r = a / b;
  if (r >= 0.5) return `${r.toFixed(1)}×`;
  return `B ${Math.round(b / a).toLocaleString('en-GB')}× slower`;
}
