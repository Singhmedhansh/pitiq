'use client';
import { motion } from 'motion/react';
import { useTrace } from './useTrace';
import { ExplainerFrame } from './ExplainerFrame';
import { formatLapTime, formatRaceClock } from '@/race/format';

const label = (us: number) => (us > 1e9 ? formatRaceClock(us) : formatLapTime(us));

interface Item { index: number; primary: number; tertiary: number; sequence: number }

/**
 * Explainer 2: what happens next is decided by a min-heap. Driven by the
 * engine's "priority_queue" demonstration trace. Items are keyed by their
 * insertion sequence, so a sift-up or sift-down shows as two events trading
 * places in the tree and in the array beneath it.
 */
export function HeapExplainer() {
  const player = useTrace('priority_queue', 1300);
  const state = player.current?.state as { items?: Item[] } | undefined;
  const items = (state?.items ?? []).slice(0, 15);
  const highlight = new Set(player.current?.highlight ?? []);
  const W = 560;
  const levels = Math.max(3, Math.ceil(Math.log2(items.length + 1)));
  const height = 34 + (levels - 1) * 64 + 26;
  const pos = (i: number) => {
    const level = Math.floor(Math.log2(i + 1));
    const first = 2 ** level - 1;
    return { x: ((i - first + 0.5) / 2 ** level) * W, y: 34 + level * 64 };
  };
  const transition = player.reduce ? { duration: 0 } : { type: 'spring' as const, stiffness: 160, damping: 22 };

  return (
    <ExplainerFrame id="explain-heap" title="The next thing to happen is always at the root" player={player} intro={
      <>
        <p>Every future event (a car finishing a sector, a pit stop, a safety car) waits in a binary min-heap ordered by time. The earliest is always at the root, so the simulation takes it in O(1) and repairs the heap in O(log n): a new event sifts up past later ones, and after the root leaves, the last item sifts down.</p>
        <p className="note">The tree and the array are the same data: the parent of slot i is slot (i − 1) / 2. Replayed from a scenario recorded by <code>binary_heap.c</code>.</p>
      </>
    }>
      <svg viewBox={`0 0 ${W} ${height}`} className="explainer-svg" role="img" aria-label={`Heap of ${items.length} events; earliest at the root`}>
        {items.map((_, i) => i > 0 && (() => { const a = pos(i), b = pos(Math.floor((i - 1) / 2)); return <line key={`e${i}`} x1={a.x} y1={a.y} x2={b.x} y2={b.y} stroke="var(--rule-strong)" />; })())}
        {items.map((it, i) => {
          const p = pos(i);
          return (
            <motion.g key={it.sequence} initial={player.reduce ? false : { opacity: 0 }} animate={{ x: p.x, y: p.y, opacity: 1 }} transition={transition}>
              <rect x={-36} y={-17} width={72} height={34} rx={3} className={`node${highlight.has(i) ? ' hl' : ''}`} />
              <text y={-1} textAnchor="middle" className="node-label small">{label(it.primary)}</text>
              <text y={12} textAnchor="middle" className="node-sub">slot {i}</text>
            </motion.g>
          );
        })}
      </svg>
      <div className="slots horizontal compact explainer-array" aria-label="The same heap as an array">
        {items.map((it, i) => (
          <motion.div layout={!player.reduce} key={it.sequence} className={`slot used${highlight.has(i) ? ' hl' : ''}`}>
            <span className="slot-index">{i}</span><span className="slot-value">{label(it.primary)}</span>
          </motion.div>
        ))}
      </div>
    </ExplainerFrame>
  );
}
