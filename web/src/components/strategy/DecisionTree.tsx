'use client';
import { useEffect, useMemo, useRef, useState } from 'react';
import type { TreeNodeJson } from '@/engine/types';
import { formatRaceClock } from '@/race/format';

const OUTCOME_LABEL: Record<string, string> = {
  best: 'Recommended', top_k: 'In the top K', complete: 'Complete strategy', expanded: 'Explored (inner node)',
  pruned: 'Pruned by the bound', rejected: 'Breaks a rule', unvisited: 'Not reached',
};
const REASON = ['', 'tyre too old', 'stint too short', 'only one compound', 'bound'];

interface Layout { x: number; y: number; node: TreeNodeJson }

/** The N-ary strategy tree exactly as the C search recorded it, with traversal playback. */
export function DecisionTree({ nodes: allNodes, traversals, truncated }: { nodes: TreeNodeJson[]; traversals?: Record<string, number[]>; truncated: boolean }) {
  const [order, setOrder] = useState<'preorder' | 'postorder' | 'levelorder'>('preorder');
  const [position, setPosition] = useState(-1);
  const [playing, setPlaying] = useState(false);
  const [focus, setFocus] = useState<TreeNodeJson | null>(null);
  const [showRejected, setShowRejected] = useState(false);
  const [mode, setMode] = useState<'recommended' | 'all' | 'branch'>('recommended');
  const [branch, setBranch] = useState<number | null>(null);
  const [zoom, setZoom] = useState(100);
  const scroller = useRef<HTMLDivElement>(null);
  const byId = useMemo(() => new Map(allNodes.map(n => [n.id, n])), [allNodes]);
  const bestPath = useMemo(() => {
    const path = new Set<number>();
    let node = allNodes.find(n => n.outcome === 'best');
    while (node && !path.has(node.id)) { path.add(node.id); node = byId.get(node.parent); }
    return path;
  }, [allNodes, byId]);
  const root = allNodes.find(n => n.parent === -1);
  const bestAvailable = bestPath.size > 0;
  useEffect(() => { setFocus(null); setBranch(null); setMode('recommended'); setZoom(100); }, [allNodes]);
  const counts = allNodes.reduce<Record<string, number>>((acc, n) => ({ ...acc, [n.outcome]: (acc[n.outcome] ?? 0) + 1 }), {});
  const nodes = useMemo(() => {
    const eligible = showRejected ? allNodes : allNodes.filter(n => n.outcome !== 'rejected');
    if (mode === 'recommended' && bestAvailable) return eligible.filter(n => bestPath.has(n.id));
    if (mode !== 'branch' || branch === null) return eligible;
    const ancestors = new Set<number>();
    let parent = byId.get(branch);
    while (parent && !ancestors.has(parent.id)) { ancestors.add(parent.id); parent = byId.get(parent.parent); }
    return eligible.filter(n => {
      if (ancestors.has(n.id)) return true;
      let current: TreeNodeJson | undefined = n;
      while (current && current.parent >= 0) {
        if (current.parent === branch) return true;
        current = byId.get(current.parent);
      }
      return false;
    });
  }, [allNodes, showRejected, mode, branch, byId, bestPath, bestAvailable]);

  const layout = useMemo(() => {
    const children = new Map<number, TreeNodeJson[]>();
    for (const n of nodes) {
      if (n.parent >= 0) children.set(n.parent, [...(children.get(n.parent) ?? []), n]);
    }
    const positions = new Map<number, Layout>();
    let leaf = 0;
    const place = (n: TreeNodeJson): number => {
      const kids = children.get(n.id) ?? [];
      let x: number;
      if (kids.length === 0) x = leaf++;
      else {
        const xs = kids.map(place);
        x = (xs[0] + xs[xs.length - 1]) / 2;
      }
      positions.set(n.id, { x, y: n.depth, node: n });
      return x;
    };
    const root = nodes.find((n) => n.parent === -1);
    if (root) place(root);
    return { positions, leaves: Math.max(leaf, 1), depth: Math.max(...nodes.map((n) => n.depth), 1) };
  }, [nodes]); // eslint-disable-line react-hooks/exhaustive-deps

  const sequence = (traversals?.[order] ?? []).filter(id => layout.positions.has(id));
  useEffect(() => {
    if (!playing) return;
    if (position >= sequence.length - 1) { setPlaying(false); return; }
    const timer = setTimeout(() => setPosition((p) => p + 1), 40);
    return () => clearTimeout(timer);
  }, [playing, position, sequence.length]);
  useEffect(() => { setPosition(-1); setPlaying(false); }, [order, nodes]);

  const visited = new Set(sequence.slice(0, position + 1));
  const current = position >= 0 ? sequence[position] : -1;
  const colW = 34;
  const compact = mode === 'recommended' && bestAvailable;
  const rowH = compact ? 58 : 80;
  const width = compact ? 340 : Math.max(300, layout.leaves * colW + 100);
  const height = (layout.depth + 1) * rowH + 36;
  const px = (l: Layout) => compact ? 34 : (width - layout.leaves * colW)/2 + l.x * colW + colW / 2;
  const py = (l: Layout) => 34 + l.y * rowH;
  const active = focus ?? byId.get(current) ?? null;
  useEffect(() => {
    if (current < 0 || !scroller.current) return;
    const item = layout.positions.get(current);
    if (item) scroller.current.scrollLeft = Math.max(0, px(item)*zoom/100 - scroller.current.clientWidth/2);
  }, [current, layout, zoom]); // eslint-disable-line react-hooks/exhaustive-deps
  const depthLabel = (d: number) => (d === 0 ? 'Now' : d === 1 ? 'Tyre now' : `Stop ${d - 1} or flag`);

  return (
    <div className="decision-tree">
      <div className="tree-view-header">
        <div><h3>{mode === 'recommended' && bestAvailable ? 'Recommended path' : mode === 'branch' ? 'Selected branch' : 'Recorded search tree'}</h3><p className="note">{mode === 'recommended' && bestAvailable ? 'Follow the engine’s selected path from current race state to the finish.' : 'Explore the nodes recorded by the C search; choose a node to inspect its branch.'}</p></div>
        <div className="segmented" role="group" aria-label="Tree view">
          <button aria-pressed={mode === 'recommended'} disabled={!bestAvailable} onClick={() => { setMode('recommended'); setFocus(null); }}>Recommended path</button>
          <button aria-pressed={mode === 'all'} onClick={() => { setMode('all'); setFocus(null); }}>Full tree</button>
        </div>
      </div>
      {mode === 'recommended' && bestAvailable && <ol className="recommended-path">
        {[...bestPath].reverse().map(id => { const n = byId.get(id)!; return <li key={id}><span className="tag">{n.depth === 0 ? 'Start' : n.endLap > 0 ? 'Finish' : n.depth === 1 ? 'Current stint' : `Pit · L${n.startLap}`}</span><strong>{n.depth === 0 ? 'Race state' : n.compound}</strong><span className="note">{n.endLap > 0 ? `To lap ${n.endLap}` : n.depth > 1 ? `After lap ${n.startLap}` : ''}</span></li>; })}
      </ol>}
      <div className="tree-toolbar">
        <div className="segmented" role="group" aria-label="Traversal order">
          {(['preorder', 'postorder', 'levelorder'] as const).map((o) => (
            <button key={o} aria-pressed={order === o} onClick={() => setOrder(o)}>{o === 'preorder' ? 'Pre-order' : o === 'postorder' ? 'Post-order' : 'Level-order'}</button>
          ))}
        </div>
        <button className="button small" onClick={() => { if (position >= sequence.length - 1) setPosition(-1); setFocus(null); setPlaying(!playing); }} disabled={!sequence.length}>
          {playing ? 'Pause traversal' : 'Play traversal'}
        </button>
        <button className="button small" disabled={position < 0} onClick={() => { setPlaying(false); setPosition(p => p-1); setFocus(null); }}>Previous node</button>
        <button className="button small" disabled={position >= sequence.length-1} onClick={() => { setPlaying(false); setPosition(p => p+1); setFocus(null); }}>Next node</button>
        <label className="check"><input type="checkbox" checked={showRejected} onChange={(e) => setShowRejected(e.target.checked)} />Show choices that break a rule</label>
        <span className="note">{position >= 0 ? `Visited ${position + 1} of ${sequence.length} nodes` : `${allNodes.length} nodes recorded${truncated ? ' (display limit reached)' : ''}`}</span>
      </div>
      <ul className="tree-legend" aria-label="Legend">
        {Object.entries(OUTCOME_LABEL).filter(([k]) => counts[k]).map(([k, label]) => (
          <li key={k}><svg width="14" height="14" aria-hidden><TreeMark outcome={k} x={7} y={7} /></svg>{label} <span className="num muted">{counts[k]}</span></li>
        ))}
      </ul>
      <div className="tree-viewport-tools">
        <span className="note">{nodes.length} visible · {allNodes.length} recorded</span>
        <label className="check">Zoom <input type="range" min="60" max="160" step="10" value={zoom} onChange={e => setZoom(Number(e.target.value))}/> {zoom}%</label>
        <button className="button small" onClick={() => { setZoom(100); if(scroller.current) scroller.current.scrollLeft=0; }}>Reset view</button>
        <button className="button small" disabled={!active || active.id === root?.id} onClick={() => { if (active) { setBranch(active.id); setMode('branch'); setFocus(null); } }}>Focus branch</button>
        {mode === 'branch' && <button className="button small" onClick={() => { setMode('all'); setFocus(null); }}>Back to full tree</button>}
      </div>
      <div className="tree-scroll" ref={scroller}>
        <svg viewBox={`0 0 ${width} ${height}`} width={width*zoom/100} height={height*zoom/100} role="group" aria-label={`Strategy decision tree with ${allNodes.length} nodes`}>
          {[...layout.positions.values()].map((l) => {
            const parent = layout.positions.get(l.node.parent);
            return parent ? <line key={`e${l.node.id}`} x1={px(parent)} y1={py(parent)} x2={px(l)} y2={py(l)} stroke={bestPath.has(l.node.id) ? 'var(--racing-red)' : visited.has(l.node.id) ? 'var(--graphite-600)' : 'var(--rule-strong)'} strokeWidth={bestPath.has(l.node.id) || visited.has(l.node.id) ? 2 : 1} /> : null;
          })}
          {[...layout.positions.values()].map((l) => (
            <g key={l.node.id}><g tabIndex={0} role="button" aria-label={compact ? nodeTitle(l.node) + ' ' + nodeSubtitle(l.node) + '. ' + describe(l.node) : describe(l.node)}
               onClick={() => setFocus(l.node)} onFocus={() => setFocus(l.node)} onKeyDown={e => { if(e.key === 'Enter' || e.key === ' ') { e.preventDefault(); setFocus(l.node); } }}>
              <circle cx={px(l)} cy={py(l)} r={13} fill="transparent"/>
              {active?.id === l.node.id && <circle cx={px(l)} cy={py(l)} r={10} fill="none" stroke="var(--racing-red)" strokeWidth={2}/>}
              <TreeMark outcome={l.node.outcome} x={px(l)} y={py(l)} big={l.node.id === current || bestPath.has(l.node.id)} />
            </g>
              {compact && <g aria-hidden="true" pointerEvents="none">
                <text x={px(l)+22} y={py(l)-2} className="tree-node-title">{nodeTitle(l.node)}</text>
                <text x={px(l)+22} y={py(l)+14} className="tree-depth">{nodeSubtitle(l.node)}</text>
              </g>}
            </g>
          ))}
          {!compact && Array.from({ length: layout.depth + 1 }, (_, d) => (
            <text key={d} x={4} y={20 + d * rowH - 8} className="tree-depth">{depthLabel(d)}</text>
          ))}
        </svg>
      </div>
      <p className="tree-detail" aria-live="polite">{active ? describe(active) : 'Select a node to see its tyre choice, outcome and predicted time.'}</p>
    </div>
  );
}

function nodeTitle(n: TreeNodeJson): string {
  return n.depth === 0 ? 'Current race state' : n.endLap > 0 ? 'Finish on ' + n.compound : n.depth === 1 ? 'Start on ' + n.compound : 'Pit at lap ' + n.startLap + ' · ' + n.compound;
}
function nodeSubtitle(n: TreeNodeJson): string {
  return n.endLap > 0 ? 'Lap ' + n.endLap + ' · Recommended' : OUTCOME_LABEL[n.outcome];
}

function describe(n: TreeNodeJson): string {
  if (n.depth === 0) return 'Root: the car as it is now.';
  const base = n.endLap > 0
    ? `Run ${n.compound} from lap ${n.startLap + 1} to the flag (lap ${n.endLap}): predicted ${formatRaceClock(n.partialUs)} for the remaining laps`
    : `${n.depth === 1 ? 'Start' : `Pit at the end of lap ${n.startLap} and fit`} ${n.compound}${n.partialUs ? `, ${formatRaceClock(n.partialUs)} decided so far` : ''}`;
  const outcome = OUTCOME_LABEL[n.outcome] ?? n.outcome;
  const reason = n.outcome === 'rejected' && REASON[n.reason] ? ` (${REASON[n.reason]})` : '';
  const bound = n.boundUs > 0 && n.outcome === 'pruned' ? `; optimistic finish ${formatRaceClock(n.boundUs)} could not beat the K-th best` : '';
  return `${base}. ${outcome}${reason}${bound}.`;
}

function TreeMark({ outcome, x, y, big }: { outcome: string; x: number; y: number; big?: boolean }) {
  const r = big ? 7 : outcome === 'best' ? 6 : 4;
  switch (outcome) {
    case 'best': return <circle cx={x} cy={y} r={r} fill="var(--racing-red)" stroke="var(--paper)" strokeWidth={1.5} />;
    case 'top_k': return <circle cx={x} cy={y} r={r} fill="var(--graphite-900)" />;
    case 'complete': return <circle cx={x} cy={y} r={r} fill="var(--paper)" stroke="var(--graphite-900)" strokeWidth={1.5} />;
    case 'expanded': return <rect x={x - r} y={y - r} width={2 * r} height={2 * r} fill="var(--graphite-600)" />;
    case 'pruned': return <g><circle cx={x} cy={y} r={r} fill="var(--paper)" stroke="var(--graphite-600)" /><line x1={x - r} y1={y + r} x2={x + r} y2={y - r} stroke="var(--graphite-600)" /></g>;
    case 'rejected': return <g stroke="#b9bdc2" strokeWidth={1.5}><line x1={x - r} y1={y - r} x2={x + r} y2={y + r} /><line x1={x - r} y1={y + r} x2={x + r} y2={y - r} /></g>;
    default: return <circle cx={x} cy={y} r={r} fill="none" stroke="var(--rule-strong)" strokeDasharray="2 2" />;
  }
}
