'use client';
import { useEffect, useMemo, useRef, useState } from 'react';
import { useRace } from '@/race/RaceProvider';
import { RaceStrip } from '@/components/RaceStrip';
import { EngineError } from '@/components/EngineError';
import { CATALOG, type LabEntry } from '@/lab/catalog';
import { StructureView } from '@/lab/StructureView';
import { IN_RACE } from '@/lab/inRace';
import { CodePanel, verifySources, type SourceBundle } from '@/lab/CodePanel';
import type { TraceJson, TraceStep } from '@/engine/types';

interface LiveState { state: Record<string, unknown>; counters: Record<string, number> | null; clockUs: number; eventsProcessed: number }
type Source = { kind: 'live'; liveIndex: number } | { kind: 'trace'; label: string; origin: 'live race' | 'demonstration'; trace: TraceJson };

const COUNTER_LABELS: Record<string, string> = {
  comparisons: 'Comparisons', pointerWrites: 'Pointer writes', elementMoves: 'Element moves', nodeVisits: 'Node visits',
  allocations: 'Allocations', frees: 'Frees', probes: 'Probes', rotations: 'Rotations',
};

export default function DsaLabPage() {
  const { status, error, engineInfo, config, frame, selectedCar, selectCar, call, revision, setPlaying, playing, speed, setSpeed } = useRace();
  const [entryId, setEntryId] = useState('dlist');
  const entry = CATALOG.find((e) => e.id === entryId) as LabEntry;
  const [source, setSource] = useState<Source>({ kind: 'live', liveIndex: 0 });
  const [live, setLive] = useState<LiveState | null>(null);
  const [step, setStep] = useState(0);
  const [stepping, setStepping] = useState(false);
  const [capturing, setCapturing] = useState(false);
  const [sources, setSources] = useState<SourceBundle | null>(null);
  const [verified, setVerified] = useState<boolean | null>(null);
  const [traversal, setTraversal] = useState<{ order: string; ids: number[]; position: number } | null>(null);
  const captureTimer = useRef<number | null>(null);
  const CAPTURE_SPEED = 64;
  const [captureNote, setCaptureNote] = useState('');
  const entryIdRef = useRef('dlist');
  entryIdRef.current = entryId;
  const liveKey = useRef('');

  useEffect(() => {
    import('@/lab/generated/sources.json').then((module) => setSources(module.default as unknown as SourceBundle));
  }, []);
  useEffect(() => {
    if (sources && engineInfo) verifySources(sources, engineInfo.sourceHashes).then(setVerified);
  }, [sources, engineInfo]);

  // Changing structure resets the view to its live state (or first demo when there is none).
  useEffect(() => {
    setStep(0);
    setStepping(false);
    setTraversal(null);
    setLive(null);
    if (captureTimer.current || capturing) stopCapture();
    setCaptureNote('');
    if (entry.live?.length) setSource({ kind: 'live', liveIndex: 0 });
    else if (entry.demos.length) loadDemo(entry.demos[0]);
  }, [entryId]); // eslint-disable-line react-hooks/exhaustive-deps

  // Live snapshots refresh with the race.
  const liveSpec = source.kind === 'live' ? entry.live?.[source.liveIndex] : undefined;
  useEffect(() => {
    if (!liveSpec || status !== 'ready') return;
    const key = `${liveSpec.which}:${selectedCar}`;
    if (revision % 8 !== 0 && live && liveKey.current === key) return;
    call<LiveState>('structure', [liveSpec.which, selectedCar]).then((r) => { liveKey.current = key; setLive(r); }).catch(() => {});
  }, [liveSpec, revision, selectedCar, status, call]); // eslint-disable-line react-hooks/exhaustive-deps

  const loadDemo = async (name: string) => {
    const result = await call<{ title: string; trace: TraceJson } | null>('demo', [name]);
    if (result) {
      setSource({ kind: 'trace', label: result.title, origin: 'demonstration', trace: result.trace });
      setStep(0);
    }
  };

  // Capture waits for the next real operation on the chosen structure. It
  // stops by itself if the race finishes, the structure is changed, the page
  // closes, the user cancels, or nothing happens within two minutes.
  const captureRun = useRef(0);
  // While waiting, the race runs at the fastest speed so a rare operation
  // (a pit stop 15 laps away) arrives in seconds; the user's speed comes back after.
  const speedBeforeCapture = useRef<number | null>(null);
  const frameRef = useRef(frame);
  frameRef.current = frame;
  const stopCapture = (message?: string) => {
    captureRun.current++;
    call('armTrace', [-1, 0]).catch(() => {});      // disarm in the engine too
    if (captureTimer.current) clearTimeout(captureTimer.current);
    captureTimer.current = null;
    setCapturing(false);
    setPlaying(false);
    if (speedBeforeCapture.current !== null) { setSpeed(speedBeforeCapture.current); speedBeforeCapture.current = null; }
    if (message) setCaptureNote(message);
  };
  const capture = async (which: number, entryAtStart: string) => {
    const mine = ++captureRun.current;
    const started = Date.now();
    setCaptureNote('');
    setCapturing(true);
    await call('armTrace', [which, selectedCar]);
    if (speedBeforeCapture.current === null) speedBeforeCapture.current = speed;
    setSpeed(CAPTURE_SPEED);
    if (!playing) setPlaying(true);
    const poll = async () => {
      if (mine !== captureRun.current) return;
      if (frameRef.current?.finished) { stopCapture('The race finished before that operation happened.'); return; }
      if (Date.now() - started > 120_000) { stopCapture('Nothing happened within two minutes; try another operation.'); return; }
      const result = await call<{ captured: boolean; trace: TraceJson }>('trace');
      if (mine !== captureRun.current || entryAtStart !== entryIdRef.current) return;
      if (result.captured && result.trace.steps.length > 0) {
        stopCapture();
        setSource({ kind: 'trace', label: `Captured from the race at ${new Date().toLocaleTimeString()}`, origin: 'live race', trace: result.trace });
        setStep(0);
        return;
      }
      captureTimer.current = window.setTimeout(poll, 250);
    };
    poll();
  };
  useEffect(() => () => { captureRun.current++; if (captureTimer.current) clearTimeout(captureTimer.current); }, []);

  const steps: TraceStep[] = source.kind === 'trace' ? source.trace.steps : [];
  useEffect(() => {
    if (!stepping) return;
    if (step >= steps.length - 1) { setStepping(false); return; }
    const timer = setTimeout(() => setStep((s) => s + 1), 900);
    return () => clearTimeout(timer);
  }, [stepping, step, steps.length]);

  // Traversal playback over the live tree (ids come from the C traversal functions).
  const runTraversal = async (order: number, name: string) => {
    if (!entry.traversal) return;
    const result = await call<{ ids: number[] }>('traversal', [entry.traversal === 'bst' ? 0 : 1, order]);
    setTraversal({ order: name, ids: result.ids, position: 0 });
  };
  useEffect(() => {
    if (!traversal || traversal.position >= Math.min(traversal.ids.length, 400) - 1) return;
    const timer = setTimeout(() => setTraversal((t) => (t ? { ...t, position: t.position + 1 } : t)), 120);
    return () => clearTimeout(timer);
  }, [traversal]);

  const current = steps[Math.min(step, steps.length - 1)];
  const state = source.kind === 'trace' ? current?.state : live?.state;
  const highlight = source.kind === 'trace' ? current?.highlight : traversal ? [traversal.ids[traversal.position]] : undefined;
  const units = useMemo(() => ['Unit I', 'Unit II', 'Unit III', 'Unit IV', 'Unit V'] as const, []);

  return (
    <>
      <RaceStrip />
      <div className="page lab-page">
        {status === 'error' && <EngineError message={error} />}
        <div className="lab-layout">
          <nav className="panel lab-index" aria-label="Data structures">
            {units.map((unit) => (
              <div key={unit}>
                <h2 className="unit">{unit}</h2>
                <ul>
                  {CATALOG.filter((e) => e.unit === unit).map((e) => (
                    <li key={e.id}><button aria-current={e.id === entryId ? 'true' : undefined} onClick={() => setEntryId(e.id)}>{e.title}</button></li>
                  ))}
                </ul>
              </div>
            ))}
          </nav>

          <section className="lab-main" aria-label={entry.title}>
            <div className="lab-head">
              <h1>{entry.title}</h1>
              <p className="variants">C: {entry.variants}</p>
              <p>{entry.purpose}</p>
            </div>

            {IN_RACE[entry.id] && (
              <section className="in-race" aria-labelledby="in-race-title">
                <h2 id="in-race-title">How PitIQ uses it in the race</h2>
                <dl>
                  {IN_RACE[entry.id].uses.map((use) => (
                    <div key={use.where}><dt>{use.where}</dt><dd>{use.how}</dd></div>
                  ))}
                </dl>
                <p className="why"><strong>Why this structure:</strong> {IN_RACE[entry.id].why}</p>
                <p className="say">“{IN_RACE[entry.id].say}”</p>
              </section>
            )}

            <div className="lab-sources" role="group" aria-label="What to show">
              {entry.live?.map((spec, i) => (
                <button key={i} className="button small" aria-pressed={source.kind === 'live' && source.liveIndex === i}
                  onClick={() => { setSource({ kind: 'live', liveIndex: i }); setLive(null); }}>
                  <span className="tag live">Live</span>{spec.label}
                </button>
              ))}
              {entry.demos.map((name) => (
                <button key={name} className="button small" aria-pressed={source.kind === 'trace' && source.origin === 'demonstration' && source.label === engineInfo?.demos.find((d) => d.name === name)?.title} onClick={() => loadDemo(name)}>
                  <span className="tag demo">Demo</span>{engineInfo?.demos.find((d) => d.name === name)?.title ?? name}
                </button>
              ))}
            </div>

            {(liveSpec?.perCar || entry.live?.some((l) => l.perCar)) && config && frame && (
              <label className="field inline-field">Car
                <select value={selectedCar} onChange={(e) => selectCar(Number(e.target.value))}>
                  {frame.cars.map((car) => <option key={car.id} value={car.id}>P{car.position} {config.drivers[car.id].code}</option>)}
                </select>
              </label>
            )}

            <div className="panel viz-panel">
              <div className="panel-head">
                <h2>{source.kind === 'live' ? liveSpec?.label ?? 'Live state' : source.label}</h2>
                <span className={`tag ${source.kind === 'live' || source.origin === 'live race' ? 'live' : 'demo'}`}>
                  {source.kind === 'live' ? 'Live race state' : source.origin === 'live race' ? 'Live race trace' : 'Demonstration scenario'}
                </span>
              </div>
              <div className="panel-body">
                {state ? <StructureView state={state as Record<string, unknown>} highlight={highlight} config={config} /> : <p className="note">Loading from the engine…</p>}
              </div>
              {source.kind === 'trace' && steps.length > 0 && (
                <div className="step-bar">
                  <div className="step-controls" role="group" aria-label="Step through the operation">
                    <button className="button icon small" onClick={() => setStep(0)} aria-label="First step">|◀</button>
                    <button className="button icon small" onClick={() => setStep((s) => Math.max(0, s - 1))} aria-label="Previous step">◀</button>
                    <button className="button small primary" onClick={() => { if (step >= steps.length - 1) setStep(0); setStepping(!stepping); }}>{stepping ? 'Pause' : 'Play'}</button>
                    <button className="button icon small" onClick={() => setStep((s) => Math.min(steps.length - 1, s + 1))} aria-label="Next step">▶</button>
                    <button className="button icon small" onClick={() => setStep(steps.length - 1)} aria-label="Last step">▶|</button>
                  </div>
                  <p className="step-message" aria-live="polite"><span className="num">Step {step + 1} of {steps.length}</span>{current?.message}</p>
                  {source.trace.truncated && <p className="note">Trace was long; only the first steps were recorded.</p>}
                </div>
              )}
              {source.kind === 'live' && liveSpec?.traceable && (
                <div className="step-bar">
                  {capturing
                    ? <><span className="note" aria-live="polite">Waiting for the operation…</span><button className="button" onClick={() => stopCapture('Capture cancelled.')}>Cancel</button></>
                    : <button className="button" onClick={() => capture(liveSpec.which, entryId)} disabled={frame?.finished}>Capture the next operation</button>}
                  <span className="note">{captureNote || `${liveSpec.captureHint} The race runs until it happens, then pauses.`}</span>
                </div>
              )}
              {source.kind === 'live' && entry.traversal && (
                <div className="step-bar">
                  <span className="note">Traverse the live tree:</span>
                  {[['Pre-order', 0], ['In-order', 1], ['Post-order', 2], ['Level-order', 3]].map(([name, order]) => (
                    <button key={name} className="button small" onClick={() => runTraversal(order as number, name as string)}>{name}</button>
                  ))}
                  {traversal && <span className="note">{traversal.order}: visited {traversal.position + 1} of {traversal.ids.length} (from the C traversal; highlighted node is the current visit)</span>}
                </div>
              )}
            </div>
          </section>

          <aside className="lab-side">
            <section className="panel">
              <div className="panel-head"><h2>C source</h2></div>
              <div className="panel-body">
                {sources ? <CodePanel sources={sources} region={entry.regions[0]} file={source.kind === 'trace' ? current?.file : undefined}
                  line={source.kind === 'trace' ? current?.line : undefined} verified={verified} /> : <p className="note">Loading source…</p>}
                <div className="region-links">
                  {entry.regions.map((name) => sources?.regions[name] && <RegionLink key={name} name={name} sources={sources} verified={verified} />)}
                </div>
              </div>
            </section>
            <section className="panel">
              <div className="panel-head"><h2>Complexity</h2></div>
              <table className="data">
                <thead><tr><th>Operation</th><th>Time</th><th>Space</th></tr></thead>
                <tbody>{entry.complexity.map((c) => <tr key={c.operation}><td>{c.operation}</td><td>{c.time}</td><td>{c.space ?? ''}</td></tr>)}</tbody>
              </table>
            </section>
            <section className="panel">
              <div className="panel-head"><h2>Operation counts</h2><span className="aside">{source.kind === 'live' ? 'since the race started' : 'this trace'}</span></div>
              <div className="panel-body">
                {source.kind === 'live' && live?.counters ? (
                  <dl className="stats compact">
                    {Object.entries(live.counters).filter(([, v]) => v > 0).map(([k, v]) => <div key={k}><dt>{COUNTER_LABELS[k] ?? k}</dt><dd>{v.toLocaleString('en-GB')}</dd></div>)}
                    {Object.values(live.counters).every((v) => v === 0) && <p className="note">No operations counted yet for this structure.</p>}
                  </dl>
                ) : source.kind === 'trace' ? (
                  <p className="note">{steps.length} recorded steps. Each step is a real line of C executed with a snapshot of the whole structure taken at that moment.</p>
                ) : <p className="note">—</p>}
              </div>
            </section>
          </aside>
        </div>
      </div>
    </>
  );
}

function RegionLink({ name, sources, verified }: { name: string; sources: SourceBundle; verified: boolean | null }) {
  const [open, setOpen] = useState(false);
  return (
    <details open={open} onToggle={(e) => setOpen((e.target as HTMLDetailsElement).open)}>
      <summary>{name}</summary>
      {open && <CodePanel sources={sources} region={name} verified={verified} />}
    </details>
  );
}
