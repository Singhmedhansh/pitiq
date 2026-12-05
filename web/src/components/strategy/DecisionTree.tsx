'use client';
import { useEffect, useMemo, useState } from 'react';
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
  const counts = allNodes.reduce<Record<string, number>>((acc, n) => ({ ...acc, [n.outcome]: (acc[n.outcome] ?? 0) + 1 }), {});
  const nodes = useMemo(() => (showRejected ? allNodes : allNodes.filter((n) => n.outcome !== 'rejected')), [allNodes, showRejected]);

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

  const sequence = (traversals?.[order] ?? []).filter((id) => showRejected || layout.positions.has(id));
  useEffect(() => {
    if (!playing) return;
    if (position >= sequence.length - 1) { setPlaying(false); return; }
    const timer = setTimeout(() => setPosition((p) => p + 1), 40);
    return () => clearTimeout(timer);
  }, [playing, position, sequence.length]);
  useEffect(() => { setPosition(-1); setPlaying(false); }, [order, nodes]);

  const visited = new Set(sequence.slice(0, position + 1));
  const current = position >= 0 ? sequence[position] : -1;
  const colW = Math.max(7, Math.min(28, 1100 / layout.leaves));
  const rowH = 78;
  const width = layout.leaves * colW + 40;
  const height = (layout.depth + 1) * rowH + 30;
  const px = (l: Layout) => 20 + l.x * colW + colW / 2;
  const py = (l: Layout) => 20 + l.y * rowH;
  const depthLabel = (d: number) => (d === 0 ? 'Now' : d === 1 ? 'Tyre now' : `Stop ${d - 1} or flag`);

  return (
    <div className="decision-tree">
      <div className="tree-toolbar">
        <div className="segmented" role="group" aria-label="Traversal order">
          {(['preorder', 'postorder', 'levelorder'] as const).map((o) => (
            <button key={o} aria-pressed={order === o} onClick={() => setOrder(o)}>{o === 'preorder' ? 'Pre-order' : o === 'postorder' ? 'Post-order' : 'Level-order'}</button>
          ))}
        </div>
        <button className="button small" onClick={() => { if (position >= sequence.length - 1) setPosition(-1); setPlaying(!playing); }} disabled={!sequence.length}>
          {playing ? 'Pause traversal' : 'Play traversal'}
        </button>
        <label className="check"><input type="checkbox" checked={showRejected} onChange={(e) => setShowRejected(e.target.checked)} />Show choices that break a rule</label>
        <span className="note">{position >= 0 ? `Visited ${position + 1} of ${sequence.length} nodes` : `${allNodes.length} nodes recorded${truncated ? ' (display limit reached)' : ''}`}</span>
      </div>
      <ul className="tree-legend" aria-label="Legend">
        {Object.entries(OUTCOME_LABEL).filter(([k]) => counts[k]).map(([k, label]) => (
          <li key={k}><svg width="14" height="14" aria-hidden><TreeMark outcome={k} x={7} y={7} /></svg>{label} <span className="num muted">{counts[k]}</span></li>
        ))}
      </ul>
      <div className="tree-scroll">
        <svg width={width} height={height} role="group" aria-label={`Strategy decision tree with ${allNodes.length} nodes`}>
          {[...layout.positions.values()].map((l) => {
            const parent = layout.positions.get(l.node.parent);
            return parent ? <line key={`e${l.node.id}`} x1={px(parent)} y1={py(parent)} x2={px(l)} y2={py(l)} stroke={visited.has(l.node.id) ? 'var(--racing-red)' : 'var(--rule)'} strokeWidth={visited.has(l.node.id) ? 1.5 : 1} /> : null;
          })}
          {[...layout.positions.values()].map((l) => (
            <g key={l.node.id} tabIndex={0} role="button" aria-label={describe(l.node)}
               onMouseEnter={() => setFocus(l.node)} onFocus={() => setFocus(l.node)}>
              <TreeMark outcome={l.node.outcome} x={px(l)} y={py(l)} big={l.node.id === current} />
            </g>
          ))}
          {Array.from({ length: layout.depth + 1 }, (_, d) => (
            <text key={d} x={4} y={20 + d * rowH - 8} className="tree-depth">{depthLabel(d)}</text>
          ))}
        </svg>
      </div>
      <p className="tree-detail" aria-live="polite">{focus ? describe(focus) : 'Hover or focus a node to see the choice it represents.'}</p>
    </div>
  );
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
