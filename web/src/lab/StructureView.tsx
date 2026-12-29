'use client';
// Draws a data-structure snapshot exactly as the C engine serialised it.
// Node ids, pointers and slot indices come from the JSON; nothing is invented.
import type { RaceConfigJson } from '@/engine/types';
import { formatLapTime, formatSeconds, formatRaceClock } from '@/race/format';

/* eslint-disable @typescript-eslint/no-explicit-any */
type Snapshot = Record<string, any>;
interface Props { state: Snapshot; highlight?: number[]; config?: RaceConfigJson | null }

const hl = (highlight: number[] | undefined, id: number) => (highlight?.includes(id) ? ' hl' : '');
const driverCode = (config: RaceConfigJson | null | undefined, id: number) => config?.drivers[id]?.code ?? `#${id}`;

export function StructureView({ state, highlight, config }: Props) {
  if (!state) return <p className="note">No data.</p>;
  switch (state.kind) {
    case 'slist': return <LinearNodes state={state} highlight={highlight} label={(n) => `Lap ${n.lap}`} sub={(n) => `${n.off[0].toUpperCase()}→${n.on[0].toUpperCase()} ${formatSeconds(n.lossUs, 1)}`} single />;
    case 'dlist': return <LinearNodes state={state} highlight={highlight} label={(n) => n.code} sub={(n) => `node ${n.id}`} />;
    case 'linked_stack': return <LinearNodes state={{ ...state, head: state.top, nodes: state.nodes.map((n: Snapshot) => ({ ...n, next: n.below })) }} highlight={highlight} label={(n) => n.plan || `item ${n.value}`} sub={(n) => `node ${n.id}`} single headLabel="top" tailLabel="bottom" />;
    case 'clist': return <Ring state={state} highlight={highlight} />;
    case 'array_stack': return <ArrayStack state={state} highlight={highlight} />;
    case 'simple_queue': return <LinearQueue state={state} highlight={highlight} />;
    case 'circular_queue': return <CircularQueueRing state={state} highlight={highlight} />;
    case 'binary_heap': return <Heap state={state} highlight={highlight} config={config} />;
    case 'heap_sort': return <HeapSortBars state={state} highlight={highlight} />;
    case 'bst': case 'avl': return <BinaryTree state={state} highlight={highlight} config={config} />;
    case 'nary_tree': return <NaryTreeView state={state} highlight={highlight} />;
    case 'hash_chaining': return <Chaining state={state} highlight={highlight} />;
    case 'hash_open': return <OpenAddressing state={state} highlight={highlight} />;
    case 'graph_list': return <AdjacencyList state={state} />;
    case 'graph_matrix': return <AdjacencyMatrix state={state} />;
    case 'fixed_pool': return <Pool state={state} />;
    default: return <pre className="note">{JSON.stringify(state, null, 1).slice(0, 800)}</pre>;
  }
}

/* ---------- linked lists (singly, doubly, linked stack) ---------- */
function LinearNodes({ state, highlight, label, sub, single, headLabel = 'head', tailLabel = 'tail' }: {
  state: Snapshot; highlight?: number[]; label: (n: Snapshot) => string; sub: (n: Snapshot) => string; single?: boolean; headLabel?: string; tailLabel?: string;
}) {
  const nodes: Snapshot[] = state.nodes ?? [];
  if (nodes.length === 0) return <p className="note">The list is empty: {headLabel} = NULL.</p>;
  const w = 104, gap = 46, h = 50, top = 40;
  const index = new Map(nodes.map((n, i) => [n.id, i]));
  const x = (i: number) => 20 + i * (w + gap);
  const width = x(nodes.length) + 40;
  return (
    <div className="viz-scroll" tabIndex={0} role="region" aria-label="Structure diagram (scrolls sideways)">
      <svg width={width} height={single ? 130 : 170} role="img" aria-label={`${state.kind}: ${nodes.map(label).join(', ')}`}>
        <defs>
          <marker id="arrow" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse"><path d="M0 0L10 5L0 10z" fill="var(--graphite-900)" /></marker>
          <marker id="arrow-red" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse"><path d="M0 0L10 5L0 10z" fill="var(--racing-red)" /></marker>
        </defs>
        {nodes.map((n, i) => {
          const isHead = n.id === state.head;
          const isTail = n.id === state.tail;
          return (
            <g key={n.id}>
              <rect x={x(i)} y={top} width={w} height={h} rx={3} className={`node${hl(highlight, n.id)}`} />
              <text x={x(i) + w / 2} y={top + 22} textAnchor="middle" className="node-label">{label(n)}</text>
              <text x={x(i) + w / 2} y={top + 38} textAnchor="middle" className="node-sub">{sub(n)}</text>
              {isHead && <text x={x(i)} y={top - 10} className="pointer-label">{headLabel}</text>}
              {isTail && <text x={x(i) + w} y={top - 10} textAnchor="end" className="pointer-label">{tailLabel}</text>}
            </g>
          );
        })}
        {nodes.map((n, i) => {
          if (n.next === -1 || n.next === undefined) {
            return <text key={`n${n.id}`} x={x(i) + w + 6} y={top + 20} className="null-label">NULL</text>;
          }
          const j = index.get(n.next);
          if (j === undefined) return null;
          const forward = j === i + 1;
          const red = hl(highlight, n.id) !== '' || hl(highlight, n.next) !== '';
          const path = forward
            ? `M${x(i) + w} ${top + 16} L${x(j) - 2} ${top + 16}`
            : `M${x(i) + w / 2} ${top} C${x(i) + w / 2} ${top - 34}, ${x(j) + w / 2} ${top - 34}, ${x(j) + w / 2 + 6} ${top - 2}`;
          return <path key={`n${n.id}`} d={path} fill="none" stroke={red ? 'var(--racing-red)' : 'var(--graphite-900)'} strokeWidth={1.6} markerEnd={red ? 'url(#arrow-red)' : 'url(#arrow)'} />;
        })}
        {!single && nodes.map((n, i) => {
          if (n.prev === -1 || n.prev === undefined) {
            return <text key={`p${n.id}`} x={x(i) - 40} y={top + h - 6} className="null-label">NULL</text>;
          }
          const j = index.get(n.prev);
          if (j === undefined) return null;
          const backward = j === i - 1;
          const red = hl(highlight, n.id) !== '' || hl(highlight, n.prev) !== '';
          const path = backward
            ? `M${x(i)} ${top + h - 14} L${x(j) + w + 2} ${top + h - 14}`
            : `M${x(i) + w / 2} ${top + h} C${x(i) + w / 2} ${top + h + 38}, ${x(j) + w / 2} ${top + h + 38}, ${x(j) + w / 2 - 6} ${top + h + 2}`;
          return <path key={`p${n.id}`} d={path} fill="none" stroke={red ? 'var(--racing-red)' : 'var(--graphite-600)'} strokeDasharray="4 3" strokeWidth={1.4} markerEnd={red ? 'url(#arrow-red)' : 'url(#arrow)'} />;
        })}
      </svg>
      {!single && <p className="note">Solid arrows: next. Dashed arrows: prev.</p>}
    </div>
  );
}

/* ---------- circular list of sectors ---------- */
function Ring({ state, highlight }: { state: Snapshot; highlight?: number[] }) {
  const nodes: Snapshot[] = state.nodes ?? [];
  const cx = 170, cy = 120, r = 82;
  const pos = (i: number) => ({ x: cx + r * Math.cos((2 * Math.PI * i) / nodes.length - Math.PI / 2), y: cy + r * Math.sin((2 * Math.PI * i) / nodes.length - Math.PI / 2) });
  return (
    <svg width={360} height={250} role="img" aria-label={`Circular list of ${nodes.length} sectors`}>
      <defs><marker id="arrow-ring" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto"><path d="M0 0L10 5L0 10z" fill="var(--graphite-900)" /></marker></defs>
      <circle cx={cx} cy={cy} r={r} fill="none" stroke="var(--rule)" strokeDasharray="3 4" />
      {nodes.map((n, i) => {
        const p = pos(i);
        const q = pos((i + 1) % nodes.length);
        const mid = { x: (p.x + q.x) / 2, y: (p.y + q.y) / 2 };
        const out = { x: cx + (mid.x - cx) * 1.35, y: cy + (mid.y - cy) * 1.35 };
        return (
          <g key={n.id}>
            {nodes.length > 1 && <path d={`M${p.x} ${p.y} Q${out.x} ${out.y} ${q.x} ${q.y}`} fill="none" stroke="var(--graphite-900)" strokeWidth={1.5} markerEnd="url(#arrow-ring)" />}
            <circle cx={p.x} cy={p.y} r={30} className={`node${hl(highlight, n.id)}`} />
            <text x={p.x} y={p.y - 2} textAnchor="middle" className="node-label">{n.name}</text>
            <text x={p.x} y={p.y + 13} textAnchor="middle" className="node-sub">{n.lengthM} m</text>
            {n.id === state.last && <text x={p.x} y={p.y + 46} textAnchor="middle" className="pointer-label">last</text>}
          </g>
        );
      })}
    </svg>
  );
}

/* ---------- array stack ---------- */
function ArrayStack({ state, highlight }: { state: Snapshot; highlight?: number[] }) {
  const slots = Array.from({ length: state.capacity }, (_, i) => state.items[i]);
  return (
    <div className="slots vertical" role="list" aria-label={`Array stack, top index ${state.top}`}>
      {slots.map((item, i) => (
        <div key={i} role="listitem" className={`slot${item ? ' used' : ''}${hl(highlight, i)}`}>
          <span className="slot-index">[{i}]</span>
          <span className="slot-value">{item ? item.plan || item.value : 'empty'}</span>
          {i === state.top && <span className="slot-pointer">← top</span>}
        </div>
      )).reverse()}
      {state.top === -1 && <p className="note">top = -1 (empty)</p>}
    </div>
  );
}

/* ---------- simple (linear) queue ---------- */
function LinearQueue({ state, highlight }: { state: Snapshot; highlight?: number[] }) {
  const byIndex = new Map((state.items as Snapshot[]).map((it) => [it.index, it]));
  const shown = Math.min(state.capacity, 40);
  return (
    <div>
      <div className="slots horizontal" role="list" aria-label={`Simple queue, front ${state.front}, rear ${state.rear}`}>
        {Array.from({ length: shown }, (_, i) => {
          const item = byIndex.get(i);
          const wasted = i < state.front && state.rear >= 0;
          return (
            <div key={i} role="listitem" className={`slot${item ? ' used' : ''}${wasted ? ' wasted' : ''}${hl(highlight, i)}`}>
              <span className="slot-index">{i}</span>
              <span className="slot-value">{item ? item.value : wasted ? 'unusable' : ''}</span>
              <span className="slot-marks">{i === state.front && state.rear >= state.front ? 'front ' : ''}{i === state.rear ? 'rear' : ''}</span>
            </div>
          );
        })}
      </div>
      <p className="note">front = {state.front}, rear = {state.rear}{state.capacity > shown ? `, first ${shown} of ${state.capacity} slots shown` : ''}. Enqueues refused while slots before front were free: {state.falseFull}.</p>
    </div>
  );
}

/* ---------- circular queue ---------- */
function CircularQueueRing({ state, highlight }: { state: Snapshot; highlight?: number[] }) {
  const n = state.capacity, cx = 150, cy = 140, r = 100;
  return (
    <div className="viz-row">
      <svg width={300} height={290} role="img" aria-label={`Circular queue, front ${state.front}, ${state.count} items`}>
        {(state.slots as (Snapshot | null)[]).map((slot, i) => {
          const a0 = (2 * Math.PI * i) / n - Math.PI / 2, a1 = (2 * Math.PI * (i + 1)) / n - Math.PI / 2;
          const p = (a: number, rr: number) => `${cx + rr * Math.cos(a)} ${cy + rr * Math.sin(a)}`;
          const d = `M${p(a0, r)} A${r} ${r} 0 0 1 ${p(a1, r)} L${p(a1, r - 36)} A${r - 36} ${r - 36} 0 0 0 ${p(a0, r - 36)} Z`;
          const mid = (a0 + a1) / 2;
          return (
            <g key={i}>
              <path d={d} className={`node${slot ? ' used' : ' empty'}${hl(highlight, i)}`} />
              <text x={cx + (r - 18) * Math.cos(mid)} y={cy + (r - 18) * Math.sin(mid) + 4} textAnchor="middle" className="node-sub">{slot ? (slot.timeUs > 1e6 ? (slot.timeUs / 1e6).toFixed(1) : slot.value) : ''}</text>
              <text x={cx + (r + 12) * Math.cos(mid)} y={cy + (r + 12) * Math.sin(mid) + 4} textAnchor="middle" className="slot-index-svg">{i}</text>
              {i === state.front && state.count > 0 && <text x={cx + (r - 58) * Math.cos(mid)} y={cy + (r - 58) * Math.sin(mid) + 4} textAnchor="middle" className="pointer-label">F</text>}
              {i === state.rear && state.count > 0 && <text x={cx + (r - 58) * Math.cos(mid)} y={cy + (r - 58) * Math.sin(mid) + 16} textAnchor="middle" className="pointer-label">R</text>}
            </g>
          );
        })}
        <text x={cx} y={cy + 4} textAnchor="middle" className="node-label">{state.count}/{n}</text>
      </svg>
      <p className="note">F = front (oldest), R = rear (newest). Values are sector times in seconds. Overwritten so far: {state.overwritten}.</p>
    </div>
  );
}

/* ---------- binary heap ---------- */
function Heap({ state, highlight, config }: { state: Snapshot; highlight?: number[]; config?: RaceConfigJson | null }) {
  const items: Snapshot[] = state.items ?? [];
  const shown = items.slice(0, 31);
  const levels = Math.max(1, Math.ceil(Math.log2(shown.length + 1)));
  const width = Math.max(600, 2 ** (levels - 1) * 74);
  const pos = (i: number) => {
    const level = Math.floor(Math.log2(i + 1));
    const first = 2 ** level - 1;
    const count = 2 ** level;
    return { x: ((i - first + 0.5) / count) * width, y: 30 + level * 62 };
  };
  const label = (it: Snapshot) => (it.primary > 1e9 ? formatRaceClock(it.primary) : it.primary > 1e6 ? formatLapTime(it.primary) : String(it.primary));
  return (
    <div className="viz-scroll" tabIndex={0} role="region" aria-label="Structure diagram (scrolls sideways)">
      <svg width={width} height={30 + levels * 62} role="img" aria-label={`${state.order} heap with ${items.length} items`}>
        {shown.map((_, i) => i > 0 && (() => { const a = pos(i), b = pos(Math.floor((i - 1) / 2)); return <line key={`e${i}`} x1={a.x} y1={a.y} x2={b.x} y2={b.y} stroke="var(--rule-strong)" />; })())}
        {shown.map((it, i) => {
          const p = pos(i);
          return (
            <g key={i}>
              <rect x={p.x - 33} y={p.y - 17} width={66} height={34} rx={3} className={`node${hl(highlight, i)}`} />
              <text x={p.x} y={p.y - 1} textAnchor="middle" className="node-label small">{label(it)}</text>
              <text x={p.x} y={p.y + 12} textAnchor="middle" className="node-sub">[{i}] {it.tertiary >= 0 && config ? driverCode(config, it.tertiary) : it.tertiary >= 0 ? `car ${it.tertiary}` : 'race ctl'}</text>
            </g>
          );
        })}
      </svg>
      <div className="slots horizontal compact" aria-label="Heap array">
        {items.slice(0, 24).map((it, i) => (
          <div key={i} className={`slot used${hl(highlight, i)}`}><span className="slot-index">{i}</span><span className="slot-value">{label(it)}</span></div>
        ))}
        {items.length > 24 && <span className="note">+{items.length - 24}</span>}
      </div>
      <p className="note">{state.order === 'min' ? 'Min-heap: each parent comes before its children; the root leaves first.' : 'Max-heap: the root is the largest key.'} Parent of i is (i − 1) / 2.{items.length > 31 ? ` Tree shows the first 31 of ${items.length}.` : ''}</p>
    </div>
  );
}

function HeapSortBars({ state, highlight }: { state: Snapshot; highlight?: number[] }) {
  const items: Snapshot[] = state.items;
  const max = Math.max(...items.map((i) => i.key)), min = Math.min(...items.map((i) => i.key));
  return (
    <div className="sort-bars" role="list" aria-label="Array being heap-sorted">
      {items.map((it, i) => (
        <div key={i} role="listitem" className={`sort-bar${hl(highlight, i)}`}>
          <span className="bar" style={{ height: `${20 + ((it.key - min) / Math.max(1, max - min)) * 100}px` }} />
          <span className="slot-value">{it.code}</span>
          <span className="slot-index">{formatLapTime(it.key)}</span>
        </div>
      ))}
    </div>
  );
}

/* ---------- binary search tree / AVL ---------- */
function BinaryTree({ state, highlight, config }: { state: Snapshot; highlight?: number[]; config?: RaceConfigJson | null }) {
  const nodes: Snapshot[] = state.nodes ?? [];
  if (nodes.length === 0) return <p className="note">The tree is empty: root = NULL.</p>;
  const byId = new Map(nodes.map((n) => [n.id, n]));
  const pos = new Map<number, { x: number; depth: number }>();
  let order = 0;
  const walk = (id: number, depth: number) => {
    const n = byId.get(id);
    if (!n) return;
    walk(n.left, depth + 1);
    pos.set(id, { x: order++, depth });
    walk(n.right, depth + 1);
  };
  walk(state.root, 0);
  const maxDepth = Math.max(...[...pos.values()].map((p) => p.depth));
  const colW = Math.max(30, Math.min(64, 1100 / Math.max(order, 1)));
  const width = order * colW + 40, height = (maxDepth + 1) * 58 + 40;
  const xy = (id: number) => { const p = pos.get(id)!; return { x: 20 + p.x * colW + colW / 2, y: 30 + p.depth * 58 }; };
  return (
    <div className="viz-scroll" tabIndex={0} role="region" aria-label="Structure diagram (scrolls sideways)">
      <svg width={width} height={height} role="img" aria-label={`${state.kind} with ${state.size} laps, height ${state.height}`}>
        {nodes.map((n) => [n.left, n.right].map((c) => (pos.has(c) && pos.has(n.id)) ? (() => { const a = xy(n.id), b = xy(c); return <line key={`${n.id}-${c}`} x1={a.x} y1={a.y} x2={b.x} y2={b.y} stroke="var(--rule-strong)" />; })() : null))}
        {nodes.filter((n) => pos.has(n.id)).map((n) => {
          const p = xy(n.id);
          return (
            <g key={n.id}>
              <circle cx={p.x} cy={p.y} r={Math.min(20, colW / 2 - 2)} className={`node${hl(highlight, n.id)}`} />
              <text x={p.x} y={p.y + 4} textAnchor="middle" className="node-label tiny">{colW > 44 ? formatLapTime(n.lapUs).replace(/^1:/, '') : ''}</text>
              <title>{`${formatLapTime(n.lapUs)} — ${driverCode(config, n.driverId)} lap ${n.lap}${n.height ? `, height ${n.height}, balance ${n.balance}` : ''}`}</title>
              {state.kind === 'avl' && colW > 44 && <text x={p.x} y={p.y + 32} textAnchor="middle" className="node-sub">{n.balance > 0 ? `+${n.balance}` : n.balance}</text>}
            </g>
          );
        })}
      </svg>
      <p className="note">{state.size} laps, height {state.height}{nodes.length < state.size ? ` (drawing the first ${nodes.length} nodes in pre-order)` : ''}. {state.kind === 'avl' ? 'Numbers under nodes are balance factors (height left − height right). Hover a node for the lap.' : 'Left = faster, right = slower. Hover a node for the lap.'}</p>
    </div>
  );
}

function NaryTreeView({ state, highlight }: { state: Snapshot; highlight?: number[] }) {
  const nodes: Snapshot[] = state.nodes ?? [];
  const children = new Map<number, Snapshot[]>();
  nodes.forEach((n) => { if (n.parent >= 0) children.set(n.parent, [...(children.get(n.parent) ?? []), n]); });
  const pos = new Map<number, { x: number; y: number }>();
  let leaf = 0;
  const place = (n: Snapshot): number => {
    const kids = children.get(n.id) ?? [];
    const x = kids.length ? (() => { const xs = kids.map(place); return (xs[0] + xs[xs.length - 1]) / 2; })() : leaf++;
    pos.set(n.id, { x, y: n.depth });
    return x;
  };
  const root = nodes.find((n) => n.parent === -1);
  if (root) place(root);
  const colW = Math.max(26, Math.min(70, 1000 / Math.max(leaf, 1)));
  const width = leaf * colW + 40;
  const treeHeight = (Math.max(...nodes.map((n) => n.depth), 0) + 1) * 70 + 30;
  return (
    <div className="viz-scroll" tabIndex={0} role="region" aria-label="Structure diagram (scrolls sideways)">
      {/* Up to 30 leaves the drawing shrinks to fit the panel, so every level stays in view; larger trees scroll. */}
      <svg width={leaf <= 30 ? '100%' : width} height={leaf <= 30 ? undefined : treeHeight} viewBox={`0 0 ${width} ${treeHeight}`}
        style={leaf <= 30 ? { maxWidth: width } : undefined} role="img" aria-label={`N-ary tree with ${nodes.length} nodes`}>
        {nodes.filter((n) => n.parent >= 0 && pos.has(n.parent)).map((n) => { const a = pos.get(n.id)!, b = pos.get(n.parent)!; return <line key={`e${n.id}`} x1={20 + a.x * colW + colW / 2} y1={24 + a.y * 70} x2={20 + b.x * colW + colW / 2} y2={24 + b.y * 70} stroke="var(--rule-strong)" />; })}
        {nodes.map((n) => { const p = pos.get(n.id)!; return (
          <g key={n.id}>
            <rect x={20 + p.x * colW + colW / 2 - 12} y={24 + p.y * 70 - 12} width={24} height={24} rx={3} className={`node${hl(highlight, n.id)} outcome-${n.outcome}`} />
            <text x={20 + p.x * colW + colW / 2} y={24 + p.y * 70 + 4} textAnchor="middle" className="node-label tiny">{n.depth === 0 ? '•' : n.compound[0].toUpperCase()}</text>
            <title>{n.depth === 0 ? 'root' : `${n.compound} from lap ${n.startLap}${n.endLap ? ` to the flag` : ''} (${n.outcome})`}</title>
          </g>
        ); })}
      </svg>
      <p className="note">Each node: the tyre fitted for a stint (S, M, H). First-child / next-sibling links; {state.size} nodes, height {state.height}.</p>
    </div>
  );
}

/* ---------- hash tables ---------- */
function Chaining({ state, highlight }: { state: Snapshot; highlight?: number[] }) {
  return (
    <div className="buckets" role="list" aria-label={`Hash table with ${state.bucketCount} buckets`}>
      {(state.buckets as Snapshot[][]).map((chain, b) => (
        <div key={b} role="listitem" className={`bucket${highlight?.[0] === b ? ' hl' : ''}`}>
          <span className="slot-index">{b}</span>
          {chain.length === 0 ? <span className="null-label">NULL</span> : chain.map((e, i) => (
            <span key={e.id} className={`chain-node${highlight?.[1] === e.id ? ' hl' : ''}`}>{e.key}{i < chain.length - 1 ? <span className="chain-arrow">→</span> : null}</span>
          ))}
        </div>
      ))}
      <p className="note">{state.size} keys, {state.bucketCount} buckets, load {(state.size / state.bucketCount).toFixed(2)}; rehashed {state.rehashes} time(s).</p>
    </div>
  );
}

function OpenAddressing({ state, highlight }: { state: Snapshot; highlight?: number[] }) {
  return (
    <div>
      <div className="slots horizontal" role="list" aria-label={`Open-addressing table, capacity ${state.capacity}`}>
        {(state.slots as Snapshot[]).map((slot, i) => (
          <div key={i} role="listitem" className={`slot ${slot.state}${hl(highlight, i)}`}>
            <span className="slot-index">{i}</span>
            <span className="slot-value">{slot.state === 'occupied' ? slot.key : slot.state === 'deleted' ? '✕' : ''}</span>
            {slot.state === 'occupied' && slot.home !== i && <span className="slot-marks">home {slot.home}</span>}
          </div>
        ))}
      </div>
      <p className="note">✕ = tombstone (deleted). A key not in its home slot was moved along by linear probing. {state.size} keys, {state.tombstones} tombstone(s).</p>
    </div>
  );
}

/* ---------- graph ---------- */
function AdjacencyList({ state }: { state: Snapshot }) {
  return (
    <table className="data adjacency">
      <thead><tr><th>Vertex</th><th>Name</th><th>Edges out (to, metres)</th></tr></thead>
      <tbody>
        {(state.vertices as Snapshot[]).map((v) => (
          <tr key={v.id}><td className="num">{v.id}</td><td>{v.name}</td>
            <td>{(v.edges as Snapshot[]).map((e) => `→ ${e.to} (${e.lengthM} m${e.type === 'pit_lane' ? ', pit' : ''})`).join('   ')}</td></tr>
        ))}
      </tbody>
    </table>
  );
}

export function AdjacencyMatrix({ state, active }: { state: Snapshot; active?: number }) {
  return (
    <div className="viz-scroll" tabIndex={0} role="region" aria-label="Structure diagram (scrolls sideways)">
      <table className="matrix">
        <thead><tr><th />{(state.rows as number[][]).map((_, j) => <th key={j}>{j}</th>)}</tr></thead>
        <tbody>
          {(state.rows as number[][]).map((row, i) => (
            <tr key={i} className={active === i ? 'active' : ''}><th>{i}</th>{row.map((w, j) => <td key={j} className={w ? 'edge' : ''} title={w ? `${i} → ${j}: ${w} m` : undefined}>{w ? '1' : ''}</td>)}</tr>
          ))}
        </tbody>
      </table>
    </div>
  );
}

function Pool({ state }: { state: Snapshot }) {
  return (
    <div>
      <div className="pool-grid" aria-label={`${state.used} of ${state.capacity} event slots in use`}>
        {(state.inUse as boolean[]).map((used, i) => <span key={i} className={`pool-cell${used ? ' used' : ''}${i === state.firstFree ? ' first-free' : ''}`} title={`slot ${i}${used ? ' in use' : ' free'}`} />)}
      </div>
      <p className="note">{state.used} of {state.capacity} slots in use (peak {state.peak}); first free slot {state.firstFree}. Dynamic blocks live now: {state.liveAllocations.toLocaleString('en-GB')}, allocated since load: {state.totalAllocations.toLocaleString('en-GB')}.</p>
    </div>
  );
}
