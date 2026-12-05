'use client';
import { useRef, type ReactElement } from 'react';
import { motion } from 'motion/react';
import { useTrace } from './useTrace';
import { ExplainerFrame } from './ExplainerFrame';

interface Node { id: number; prev: number; next: number; code: string }

/** True when every next/prev pair agrees, i.e. the list is not mid-rewire. */
function consistent(nodes: Node[]): boolean {
  const byId = new Map(nodes.map((n) => [n.id, n]));
  return nodes.every((n) => n.next === -1 || byId.get(n.next)?.prev === n.id);
}

/**
 * Explainer 1: an overtake in the standings list. Driven by the engine's
 * "dlist" demonstration trace. Pointers are drawn from the snapshot of each
 * step, so the six pointer writes appear two at a time (three steps); cars only slide to
 * their new places once the list is consistent again.
 */
export function OvertakeExplainer() {
  const player = useTrace('dlist', 1700);
  const order = useRef<number[]>([]);
  const state = player.current?.state as { nodes?: Node[]; head?: number; tail?: number } | undefined;
  const nodes = state?.nodes ?? [];
  if (nodes.length && (order.current.length === 0 || consistent(nodes))) {
    const seen = new Set<number>();
    const list: number[] = [];
    let cur = state?.head ?? -1;
    const byId = new Map(nodes.map((n) => [n.id, n]));
    while (cur !== -1 && !seen.has(cur) && byId.has(cur)) { seen.add(cur); list.push(cur); cur = byId.get(cur)!.next; }
    nodes.forEach((n) => { if (!seen.has(n.id)) list.push(n.id); });
    order.current = list;
  }
  const slot = new Map(order.current.map((id, i) => [id, i]));
  const W = 110, GAP = 34, Y = 56, H = 44;
  const x = (id: number) => 16 + (slot.get(id) ?? 0) * (W + GAP);
  const width = 16 + Math.max(order.current.length, 1) * (W + GAP);
  const highlight = new Set(player.current?.highlight ?? []);
  const transition = player.reduce ? { duration: 0 } : { type: 'spring' as const, stiffness: 140, damping: 20 };

  return (
    <ExplainerFrame id="explain-overtake" title="An overtake is six pointer writes" player={player} intro={
      <>
        <p>The running order is a doubly linked list: each car&apos;s node points to the car ahead (prev) and the car behind (next). When one car passes another, the engine does not shuffle an array or re-sort the field. It swaps two neighbouring nodes by rewriting six pointers, in constant time however long the list is. The same trace then retires a car (an O(1) unlink) and adds one back (an insert).</p>
        <p className="note">A pointer that skips over a node is drawn as an arc.</p>
        <p className="note">Upper arrows are next, lower arrows are prev. Replayed from a deterministic scenario recorded by <code>dlist_swap_adjacent</code> in the C engine.</p>
      </>
    }>
      <div className="viz-scroll" tabIndex={0} role="region" aria-label="Linked list diagram (scrolls sideways)"><svg viewBox={`0 0 ${width} 170`} className="explainer-svg wide" role="img" aria-label={`List order: ${order.current.map((id) => nodes.find((n) => n.id === id)?.code).join(', ')}`}>
        <defs>
          <marker id="ov-arrow" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse"><path d="M0 0L10 5L0 10z" fill="var(--graphite-900)" /></marker>
        </defs>
        {nodes.map((n) => {
          const links: ReactElement[] = [];
          if (n.next !== -1 && slot.has(n.next)) {
            const a = x(n.id) + W, b = x(n.next), forward = slot.get(n.next) === (slot.get(n.id) ?? 0) + 1;
            links.push(<motion.path key={`n${n.id}`} initial={false} animate={{ d: forward ? `M${a},${Y + 12} C${a},${Y + 12} ${b},${Y + 12} ${b},${Y + 12}` : `M${x(n.id) + W / 2},${Y} C${x(n.id) + W / 2},${Y - 40} ${b + W / 2},${Y - 40} ${b + W / 2},${Y}` }} transition={transition} fill="none" stroke="var(--graphite-900)" strokeWidth={1.6} markerEnd="url(#ov-arrow)" />);
          }
          if (n.prev !== -1 && slot.has(n.prev)) {
            const a = x(n.id), b = x(n.prev) + W, backward = slot.get(n.prev) === (slot.get(n.id) ?? 0) - 1;
            links.push(<motion.path key={`p${n.id}`} initial={false} animate={{ d: backward ? `M${a},${Y + H - 12} C${a},${Y + H - 12} ${b},${Y + H - 12} ${b},${Y + H - 12}` : `M${x(n.id) + W / 2},${Y + H} C${x(n.id) + W / 2},${Y + H + 40} ${x(n.prev) + W / 2},${Y + H + 40} ${x(n.prev) + W / 2},${Y + H}` }} transition={transition} fill="none" stroke="var(--graphite-600)" strokeWidth={1.3} strokeDasharray="4 3" markerEnd="url(#ov-arrow)" />);
          }
          return links;
        })}
        {nodes.map((n) => (
          <motion.g key={n.id} initial={false} animate={{ x: x(n.id) }} transition={transition}>
            <rect x={0} y={Y} width={W} height={H} rx={3} className={`node${highlight.has(n.id) ? ' hl' : ''}`} />
            <text x={W / 2} y={Y + 27} textAnchor="middle" className="node-label">{n.code}</text>
            {n.id === state?.head && <text x={0} y={Y - 26} className="pointer-label">head</text>}
          </motion.g>
        ))}
      </svg></div>
    </ExplainerFrame>
  );
}
