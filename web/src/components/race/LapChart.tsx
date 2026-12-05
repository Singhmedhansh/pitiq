'use client';
import { scaleLinear } from 'd3-scale';
import { line } from 'd3-shape';
import { useState } from 'react';
import { formatLapTime } from '@/race/format';

interface Props { laps: [number, number][]; totalLaps: number; pitLaps: number[]; label: string }

/** Lap times of one car, read from the engine's AVL lap index. One series: the title names it. */
export function LapChart({ laps, totalLaps, pitLaps, label }: Props) {
  const [hover, setHover] = useState<number | null>(null);
  const sorted = [...laps].sort((a, b) => a[0] - b[0]);
  const width = 520, height = 170, m = { l: 52, r: 12, t: 12, b: 26 };
  if (sorted.length < 2) return <p className="empty">Lap times appear after two laps.</p>;
  // Ignore pit laps and the standing start when choosing the vertical scale.
  const values = sorted.filter(([lap]) => lap > 1 && !pitLaps.includes(lap) && !pitLaps.includes(lap - 1)).map(([, us]) => us);
  const lo = Math.min(...(values.length ? values : sorted.map((d) => d[1])));
  const hi = Math.max(...(values.length ? values : sorted.map((d) => d[1])));
  const x = scaleLinear().domain([1, Math.max(totalLaps, 2)]).range([m.l, width - m.r]);
  const y = scaleLinear().domain([lo - 300000, hi + 300000]).range([height - m.b, m.t]).clamp(true);
  const path = line<[number, number]>().x((d) => x(d[0])).y((d) => y(d[1]))(sorted) ?? '';
  const ticks = y.ticks(4);
  const hovered = hover != null ? sorted.find((d) => d[0] === hover) : null;
  return (
    <figure className="chart">
      <figcaption className="sr-only">{label}</figcaption>
      <svg viewBox={`0 0 ${width} ${height}`} role="img" aria-label={label}
        onMouseLeave={() => setHover(null)}
        onMouseMove={(e) => {
          const box = (e.currentTarget as SVGSVGElement).getBoundingClientRect();
          const lap = Math.round(x.invert(((e.clientX - box.left) / box.width) * width));
          setHover(Math.max(1, Math.min(lap, sorted[sorted.length - 1][0])));
        }}>
        {ticks.map((t) => (
          <g key={t}>
            <line x1={m.l} x2={width - m.r} y1={y(t)} y2={y(t)} stroke="var(--tarmac-100)" />
            <text x={m.l - 6} y={y(t) + 4} textAnchor="end" className="axis">{formatLapTime(t)}</text>
          </g>
        ))}
        {pitLaps.map((lap) => <line key={lap} x1={x(lap)} x2={x(lap)} y1={m.t} y2={height - m.b} stroke="var(--rule-strong)" strokeDasharray="3 3" />)}
        <path d={path} fill="none" stroke="var(--graphite-900)" strokeWidth={2} />
        {x.ticks(6).map((t) => <text key={t} x={x(t)} y={height - 8} textAnchor="middle" className="axis">L{t}</text>)}
        {hovered && (
          <g>
            <line x1={x(hovered[0])} x2={x(hovered[0])} y1={m.t} y2={height - m.b} stroke="var(--graphite-600)" />
            <circle cx={x(hovered[0])} cy={y(hovered[1])} r={4} fill="var(--paper)" stroke="var(--graphite-900)" strokeWidth={2} />
            <text x={Math.min(x(hovered[0]) + 8, width - 90)} y={m.t + 12} className="tooltip-text">Lap {hovered[0]}: {formatLapTime(hovered[1])}</text>
          </g>
        )}
      </svg>
    </figure>
  );
}
