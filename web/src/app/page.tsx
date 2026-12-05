'use client';
import Link from 'next/link';
import { useEffect, useRef } from 'react';
import { motion, useReducedMotion } from 'motion/react';
import { useRace } from '@/race/RaceProvider';
import { CircuitMap } from '@/components/race/CircuitMap';
import { EngineError } from '@/components/EngineError';
import { OvertakeExplainer } from '@/components/explainers/OvertakeExplainer';
import { HeapExplainer } from '@/components/explainers/HeapExplainer';
import { formatGap } from '@/race/format';

const FAMILIES = [
  { family: 'Linked lists', variants: 'singly, doubly, circular', job: 'Pit-stop history, the running order, the lap of sectors', href: '/lab/' },
  { family: 'Stacks', variants: 'array, linked', job: 'Depth-first strategy search; undo and redo in the plan editor', href: '/strategy/' },
  { family: 'Queues', variants: 'simple, circular, priority', job: 'Breadth-first search, rolling telemetry, the event queue', href: '/lab/' },
  { family: 'Heap', variants: 'binary heap (min or max)', job: 'Next event in the simulation; the best K strategies; heap sort', href: '/lab/' },
  { family: 'Trees', variants: 'N-ary, binary search, AVL', job: 'The strategy decision tree; the index of every lap', href: '/strategy/' },
  { family: 'Graphs', variants: 'adjacency list, adjacency matrix', job: 'Each circuit and its pit lane, searched with BFS and DFS', href: '/circuits/' },
  { family: 'Hash tables', variants: 'separate chaining, open addressing', job: 'Finding a driver or a team by code', href: '/lab/' },
];

const PAGES = [
  { href: '/race/', title: 'Race Control', text: 'Watch a full race, call a safety car or rain, and inspect any car.' },
  { href: '/strategy/', title: 'Strategy Lab', text: 'Search the tree of pit-stop plans and edit one with undo and redo.' },
  { href: '/lab/', title: 'DSA Laboratory', text: 'Step through every structure, one C step at a time, against its real source.' },
  { href: '/performance/', title: 'Performance', text: 'Measure each structure against a simpler one, in your browser.' },
  { href: '/circuits/', title: 'Circuit Explorer', text: 'Breadth-first and depth-first search over each circuit graph.' },
  { href: '/docs/', title: 'Documentation', text: 'How it works, how to build it, and the academic report.' },
];

export default function OverviewPage() {
  const { status, error, circuit, frame, config, playing, setPlaying, selectedCar, selectCar } = useRace();
  const reduce = useReducedMotion();
  const started = useRef(false);

  // The hero is the real race, running. Readers who prefer reduced motion start it themselves.
  useEffect(() => {
    if (status === 'ready' && !started.current && !reduce && frame && !frame.finished) {
      started.current = true;
      setPlaying(true);
    }
  }, [status, reduce, frame, setPlaying]);

  const top = frame?.cars.slice(0, 8) ?? [];
  return (
    <div className="overview">
      {status === 'error' && <div className="page"><EngineError message={error} /></div>}
      <section className="hero" aria-labelledby="hero-title">
        <div className="hero-text">
          <div className="hero-kicker"><span className="hero-mark" aria-hidden/> Motorsport engineering · DSA project</div>
          <h1 id="hero-title" className="hero-title">Race on.<br/>Think faster.<span className="sr-only"> PitIQ</span></h1>
          <p className="hero-lede">A Formula 1 strategy simulator powered by real data structures in C. Race, make pit calls and inspect the algorithms behind every decision.</p>
          <div className="hero-actions">
            <Link className="button primary large" href="/race/">Open Race Control</Link>
            <Link className="button large" href="/lab/">Open the DSA Laboratory</Link>
          </div>
          <p className="hero-meta">
            {frame && config && circuit
              ? <>Lap <span className="num">{Math.min(frame.leaderLaps + 1, frame.totalLaps)}</span> of {frame.totalLaps} at {circuit.name.replace(' (simplified layout)', '')}, {frame.eventsProcessed.toLocaleString('en-GB')} events processed so far. <button className="link-button" onClick={() => setPlaying(!playing)}>{playing ? 'Pause the race' : 'Run the race'}</button></>
              : status === 'loading' ? 'Starting the engine…' : ''}
          </p>
        </div>
        <div className="hero-race">
          <div className="hero-console-head"><span><i className="live-dot"/> Live simulation</span><strong>{circuit?.name.replace(' (simplified layout)', '') ?? 'Race briefing'}</strong><span>{frame ? `Lap ${Math.min(frame.leaderLaps + 1, frame.totalLaps)}/${frame.totalLaps}` : 'Engine loading'}</span></div>
          {circuit && <CircuitMap circuit={circuit} frame={frame} config={config} selectedCar={selectedCar} onSelect={selectCar} compact title={`${circuit.name}, live simulation`} />}
          {frame && config && (
            <div className="hero-order">
              <p className="hero-order-note">Running order: a doubly linked list</p>
              <ol>
                {top.map((car) => (
                  <motion.li layout={!reduce} key={car.id}>
                    <span className="pos num">{car.position}</span>
                    <span className={`team-bar${config.drivers[car.id].teamId >= 8 ? ' hollow' : ''}`} style={{ '--team': config.teams[config.drivers[car.id].teamId].colour } as React.CSSProperties} aria-hidden />
                    <span className="code">{config.drivers[car.id].code}</span>
                    <span className="gap num">{car.position === 1 ? 'Leader' : formatGap(car.intervalUs, car.lapsDown)}</span>
                  </motion.li>
                ))}
              </ol>
            </div>
          )}
        </div>
        <div className="hero-proof"><span><strong>16</strong> C implementations</span><span><strong>3</strong> circuits</span><span><strong>22</strong> drivers · 11 teams</span></div>
        <p className="hero-disclaimer">2026 F1 grid (December 2026). Simulated performance; circuit outlines are approximate. Not affiliated with Formula 1.</p>
      </section>

      <div className="page overview-body">
        <OvertakeExplainer />
        <HeapExplainer />

        <section className="families" aria-labelledby="families-title">
          <h2 id="families-title">Seven structure families, sixteen C implementations</h2>
          <p className="lede">Counted honestly: a family is the abstract structure, an implementation is a separate C module. Algorithms (sorting, traversals, BFS and DFS, branch and bound) are counted apart.</p>
          <div className="table-wrap"><table className="data families-table">
            <thead><tr><th>Family</th><th>Implementations</th><th>Its job in the race</th></tr></thead>
            <tbody>
              {FAMILIES.map((f) => (
                <tr key={f.family}><td><Link href={f.href}>{f.family}</Link></td><td>{f.variants}</td><td>{f.job}</td></tr>
              ))}
            </tbody>
          </table></div>
        </section>

        <nav className="page-index" aria-labelledby="pages-title">
          <h2 id="pages-title">Where to go next</h2>
          <ul>
            {PAGES.map((p) => (
              <li key={p.href}><Link href={p.href}>{p.title}</Link><span>{p.text}</span></li>
            ))}
          </ul>
        </nav>
      </div>
    </div>
  );
}
