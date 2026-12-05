'use client';
import { useEffect, useMemo, useState } from 'react';
import { useRace } from '@/race/RaceProvider';
import { EngineError } from '@/components/EngineError';
import { AdjacencyMatrix } from '@/lab/StructureView';
import { CodePanel, verifySources, type SourceBundle } from '@/lab/CodePanel';
import { circuitViewBox, outlinePath } from '@/race/geometry';
import type { CircuitJson } from '@/engine/types';

interface SearchJson {
  algorithm: 'bfs' | 'dfs'; representation: 'list' | 'matrix'; start: number;
  result: { visitedCount: number; order: number[]; frontier: number[]; parent: number[]; distance: number[]; nodeVisits: number };
  pitExitReachableFromPitEntry: boolean;
}

const CIRCUITS = [0, 1, 2];
const TYPE_LABEL: Record<string, string> = {
  track: 'Corner', sector_line: 'Sector line', pit_entry: 'Pit entry', pit_box: 'Pit box', pit_exit: 'Pit exit',
};

export default function CircuitExplorerPage() {
  const { status, error, engineInfo, call } = useRace();
  const [circuitId, setCircuitId] = useState(0);
  const [circuits, setCircuits] = useState<(CircuitJson | null)[]>([null, null, null]);
  const [algorithm, setAlgorithm] = useState<'bfs' | 'dfs'>('bfs');
  const [representation, setRepresentation] = useState<'list' | 'matrix'>('list');
  const [start, setStart] = useState(0);
  const [search, setSearch] = useState<SearchJson | null>(null);
  const [costs, setCosts] = useState<{ list: number; matrix: number } | null>(null);
  const [step, setStep] = useState(0);
  const [playing, setPlaying] = useState(false);
  const [sources, setSources] = useState<SourceBundle | null>(null);
  const [verified, setVerified] = useState<boolean | null>(null);

  useEffect(() => {
    import('@/lab/generated/sources.json').then((m) => setSources(m.default as unknown as SourceBundle));
  }, []);
  useEffect(() => {
    if (sources && engineInfo) verifySources(sources, engineInfo.sourceHashes).then(setVerified);
  }, [sources, engineInfo]);

  useEffect(() => {
    if (status !== 'ready') return;
    Promise.all(CIRCUITS.map((id) => call<CircuitJson>('circuit', [id]))).then(setCircuits);
  }, [status, call]);

  const circuit = circuits[circuitId];
  useEffect(() => { if (circuit) setStart(circuit.startVertex); }, [circuit]);
  // When the circuit changes, the chosen start may not exist on the new one
  // until the effect above runs: never search from a vertex that isn't there.
  const validStart = circuit && start >= 0 && start < circuit.graph.vertexCount ? start : circuit?.startVertex ?? 0;

  // Every search runs in C (graph_search.c); the page only replays the visit order it returns.
  useEffect(() => {
    if (status !== 'ready' || !circuit) return;
    const bfs = algorithm === 'bfs';
    let stale = false;
    Promise.all([
      call<SearchJson | null>('graphSearch', [circuitId, validStart, bfs, representation === 'matrix']),
      call<SearchJson | null>('graphSearch', [circuitId, validStart, bfs, false]),
      call<SearchJson | null>('graphSearch', [circuitId, validStart, bfs, true]),
    ]).then(([main, list, matrix]) => {
      if (stale || !main || !list || !matrix) return;
      setSearch(main);
      setCosts({ list: list.result.nodeVisits, matrix: matrix.result.nodeVisits });
      setStep(0);
      setPlaying(true);
    }).catch(() => { /* the engine error is shown by the page banner */ });
    return () => { stale = true; };
  }, [status, circuit, circuitId, algorithm, representation, validStart, call]);

  const total = search?.result.visitedCount ?? 0;
  useEffect(() => {
    if (!playing) return;
    if (step >= total - 1) { setPlaying(false); return; }
    const timer = setTimeout(() => setStep((s) => s + 1), 420);
    return () => clearTimeout(timer);
  }, [playing, step, total]);

  const visitedSet = useMemo(() => new Set(search?.result.order.slice(0, step + 1) ?? []), [search, step]);
  const current = search?.result.order[step];
  const outline = useMemo(() => (circuit ? outlinePath(circuit.outline) : ''), [circuit]);
  const pit = useMemo(() => (circuit ? outlinePath(circuit.pitLane, false) : ''), [circuit]);

  return (
    <div className="page explorer-page">
      {status === 'error' && <EngineError message={error} />}
      <div className="page-head">
        <div>
        <h1>Circuit Explorer</h1>
        <p className="lede">Each circuit is a directed graph: corners and sector lines joined by track edges, plus a pit-lane branch. The same graph is stored twice, as an adjacency list and an adjacency matrix, and searched from C with breadth-first search (a queue) or depth-first search (an explicit stack).</p>
        </div>
      </div>

      <div className="explorer-controls" role="group" aria-label="Search settings">
        <div className="segmented" role="group" aria-label="Circuit">
          {CIRCUITS.map((id) => (
            <button key={id} aria-pressed={circuitId === id} onClick={() => setCircuitId(id)}>{circuits[id]?.name.replace(' (simplified layout)', '') ?? '…'}</button>
          ))}
        </div>
        <div className="segmented" role="group" aria-label="Algorithm">
          <button aria-pressed={algorithm === 'bfs'} onClick={() => setAlgorithm('bfs')}>Breadth-first</button>
          <button aria-pressed={algorithm === 'dfs'} onClick={() => setAlgorithm('dfs')}>Depth-first</button>
        </div>
        <div className="segmented" role="group" aria-label="Representation">
          <button aria-pressed={representation === 'list'} onClick={() => setRepresentation('list')}>Adjacency list</button>
          <button aria-pressed={representation === 'matrix'} onClick={() => setRepresentation('matrix')}>Adjacency matrix</button>
        </div>
        {circuit && (
          <label className="field inline-field">Start at
            <select value={start} onChange={(e) => setStart(Number(e.target.value))}>
              {circuit.graph.vertices.map((v) => <option key={v.id} value={v.id}>{v.id}: {v.name}</option>)}
            </select>
          </label>
        )}
      </div>

      <div className="explorer-layout">
        <section className="panel" aria-label="Graph on the circuit">
          <div className="panel-head">
            <h2>{circuit ? `${circuit.name}: ${circuit.graph.vertexCount} vertices, ${circuit.graph.edgeCount} edges` : 'Loading circuit…'}</h2>
            <span className="tag live">From the engine</span>
          </div>
          <div className="panel-body">
            {circuit && search && (
              <svg viewBox={circuitViewBox(circuit, 70)} className="graph-map" role="img" aria-label={`${circuit.name} graph with ${algorithm.toUpperCase()} progress`}>
                <defs>
                  <marker id="arrow" viewBox="0 0 10 10" refX="10" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">
                    <path d="M0,0 L10,5 L0,10 z" fill="var(--graphite-600)" />
                  </marker>
                  <marker id="arrow-red" viewBox="0 0 10 10" refX="10" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">
                    <path d="M0,0 L10,5 L0,10 z" fill="var(--racing-red)" />
                  </marker>
                </defs>
                <path d={outline} fill="none" stroke="#dce0df" strokeWidth={35} strokeLinejoin="round" />
                <path d={pit} fill="none" stroke="#aeb8bf" strokeWidth={8} strokeDasharray="6 5" />
                {circuit.graph.vertices.flatMap((v) => v.edges.map((e) => {
                  const to = circuit.graph.vertices[e.to];
                  const inTree = visitedSet.has(e.to) && search.result.parent[e.to] === v.id;
                  const dx = to.x - v.x, dy = to.y - v.y, len = Math.hypot(dx, dy) || 1, r = 15;
                  return (
                    <line key={`${v.id}-${e.to}`} x1={v.x + (dx / len) * r} y1={v.y + (dy / len) * r} x2={to.x - (dx / len) * r} y2={to.y - (dy / len) * r}
                      stroke={inTree ? 'var(--racing-red)' : 'var(--graphite-600)'} strokeWidth={inTree ? 3 : 1.2}
                      strokeDasharray={e.type === 'pit_lane' ? '5 4' : undefined} markerEnd={`url(#${inTree ? 'arrow-red' : 'arrow'})`} />
                  );
                }))}
                {circuit.graph.vertices.map((v) => {
                  const visited = visitedSet.has(v.id);
                  const isCurrent = v.id === current;
                  return (
                    <g key={v.id}>
                      <title>{`${v.id}: ${v.name} (${TYPE_LABEL[v.type] ?? v.type})${visited ? `, ${search.result.distance[v.id]} edges from the start` : ''}`}</title>
                      <circle cx={v.x} cy={v.y} r={isCurrent ? 16 : 13}
                        className={`gnode ${v.type}${visited ? ' visited' : ''}${isCurrent ? ' current' : ''}`} />
                      <text x={v.x} y={v.y + 4} textAnchor="middle" className={`gnode-label${visited ? ' visited' : ''}`}>{v.id}</text>
                      {visited && <text x={v.x + 17} y={v.y - 13} className="gnode-dist">d={search.result.distance[v.id]}</text>}
                    </g>
                  );
                })}
              </svg>
            )}
            <p className="note">Red edges form the {algorithm === 'bfs' ? 'breadth-first' : 'depth-first'} search tree (each vertex&apos;s parent). d is the number of edges from the start. Dashed edges are the pit lane. Hover a vertex for its name.</p>
          </div>
          {search && (
            <div className="step-bar">
              <div className="step-controls" role="group" aria-label="Step through the search">
                <button className="button icon small" onClick={() => { setPlaying(false); setStep(0); }} aria-label="First visit">|◀</button>
                <button className="button icon small" onClick={() => { setPlaying(false); setStep((s) => Math.max(0, s - 1)); }} aria-label="Previous visit">◀</button>
                <button className="button small primary" onClick={() => { if (step >= total - 1) setStep(0); setPlaying(!playing); }}>{playing ? 'Pause' : 'Play'}</button>
                <button className="button icon small" onClick={() => { setPlaying(false); setStep((s) => Math.min(total - 1, s + 1)); }} aria-label="Next visit">▶</button>
                <button className="button icon small" onClick={() => { setPlaying(false); setStep(total - 1); }} aria-label="Last visit">▶|</button>
              </div>
              <p className="step-message" aria-live="polite">
                <span className="num">Visit {step + 1} of {total}</span>
                {circuit && current !== undefined && `${circuit.graph.vertices[current].name}; ${algorithm === 'bfs' ? 'queue' : 'stack'} now holds ${search.result.frontier[step]}`}
              </p>
            </div>
          )}
        </section>

        <aside className="explorer-side">
          <section className="panel">
            <div className="panel-head"><h2>Visit order</h2><span className="aside">{algorithm === 'bfs' ? 'queue: first in, first out' : 'stack: last in, first out'}</span></div>
            <div className="panel-body">
              <ol className="visit-order">
                {search?.result.order.map((id, i) => (
                  <li key={i} className={i === step ? 'hl' : i < step ? 'done' : ''}>{id}</li>
                ))}
              </ol>
            </div>
          </section>
          <section className="panel">
            <div className="panel-head"><h2>List or matrix</h2><span className="aside">same search, both stores</span></div>
            <table className="data">
              <thead><tr><th>Representation</th><th>Cells or nodes read</th><th>Memory</th></tr></thead>
              <tbody>
                <tr><td>Adjacency list</td><td className="num">{costs?.list ?? '—'}</td><td>O(V + E)</td></tr>
                <tr><td>Adjacency matrix</td><td className="num">{costs?.matrix ?? '—'}</td><td>O(V²)</td></tr>
              </tbody>
            </table>
            <p className="note pad">Counted by the C code while searching. The list reads only real edges (O(V + E)); the matrix reads every cell of each visited row (O(V²)).</p>
          </section>
          <section className="panel">
            <div className="panel-head"><h2>Pit connectivity</h2></div>
            <div className="panel-body">
              {search && circuit ? (
                <p className="pit-check"><span className={`tag ${search.pitExitReachableFromPitEntry ? 'live' : 'warn'}`}>{search.pitExitReachableFromPitEntry ? 'Reachable' : 'Not reachable'}</span>
                  Pit exit (vertex {circuit.pitExitVertex}) from pit entry (vertex {circuit.pitEntryVertex}), worked out with BFS by <code>graph_reachable</code> in C, with this search.</p>
              ) : <p className="note">—</p>}
            </div>
          </section>
        </aside>
      </div>

      {circuit && (
        <div className="explorer-tables">
          <section className="panel">
            <div className="panel-head"><h2>Adjacency list</h2><span className="aside">graph_list.c, edges kept sorted by destination</span></div>
            <div className="table-scroll">
              <table className="data adjacency">
                <thead><tr><th>Vertex</th><th>Name</th><th>Edges (to, metres)</th></tr></thead>
                <tbody>
                  {circuit.graph.vertices.map((v) => (
                    <tr key={v.id} className={v.id === current ? 'active' : ''}>
                      <td className="num">{v.id}</td><td>{v.name}</td>
                      <td>{v.edges.map((e) => `→ ${e.to} (${e.lengthM} m${e.type === 'pit_lane' ? ', pit' : ''})`).join('   ') || 'none'}</td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </div>
          </section>
          <section className="panel">
            <div className="panel-head"><h2>Adjacency matrix</h2><span className="aside">graph_matrix.c; the visited row is outlined</span></div>
            <div className="panel-body"><AdjacencyMatrix state={circuit.matrix as unknown as Record<string, unknown>} active={current} /></div>
          </section>
          <section className="panel">
            <div className="panel-head"><h2>C source</h2></div>
            <div className="panel-body">
              {sources && <CodePanel sources={sources} region={algorithm === 'bfs' ? 'graph_bfs' : 'graph_dfs'} verified={verified} />}
              {sources && <details className="region-links"><summary>graph_neighbours: list vs matrix</summary><CodePanel sources={sources} region="graph_neighbours" verified={verified} /></details>}
            </div>
          </section>
        </div>
      )}
    </div>
  );
}
