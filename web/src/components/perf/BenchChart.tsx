'use client';
import { useState } from 'react';
import { scaleLog, scalePoint } from 'd3-scale';
import { formatNs, type BenchRow } from './bench';

const SERIES = [
  { key: 'a' as const, color: 'var(--series-a)', shape: 'circle' },
  { key: 'b' as const, color: 'var(--series-b)', shape: 'square' },
];

/** Median time per run against problem size (log time axis), IQR as whiskers. Hover shows exact values. */
export function BenchChart({ rows, labels, sizeLabel }: { rows: BenchRow[]; labels: [string, string]; sizeLabel: string }) {
  const [hover, setHover] = useState<{ row: BenchRow; key: 'a' | 'b' } | null>(null);
  const W = 520, H = 200, m = { l: 64, r: 16, t: 12, b: 40 };
  const values = rows.flatMap((r) => [r.a.q1Ns, r.a.q3Ns, r.b.q1Ns, r.b.q3Ns]).filter((v) => v > 0);
  if (values.length === 0) return null;
  const lo = Math.max(1, Math.min(...values) / 1.6), hi = Math.max(...values) * 1.6;
  const x = scalePoint<string>().domain(rows.map((r) => String(r.size))).range([m.l, W - m.r]).padding(0.5);
  const y = scaleLog().domain([lo, hi]).range([H - m.b, m.t]).nice();
  const ticks = y.ticks(4).filter((t) => Number.isInteger(Math.log10(t)));
  const point = (r: BenchRow, k: 'a' | 'b') => ({ cx: (x(String(r.size)) ?? 0) + (k === 'a' ? -5 : 5), cy: y(Math.max(lo, r[k].medianNs)) });

  return (
    <figure className="bench-chart">
      <div className="bench-plot">
        <svg viewBox={`0 0 ${W} ${H}`} role="img" aria-label={`Median time per run for ${labels[0]} and ${labels[1]} at each ${sizeLabel}; table below has the values.`}>
          {ticks.map((t) => (
            <g key={t}>
              <line x1={m.l} x2={W - m.r} y1={y(t)} y2={y(t)} className="grid" />
              <text x={m.l - 8} y={y(t) + 4} textAnchor="end" className="tick">{formatNs(t)}</text>
            </g>
          ))}
          {rows.map((r) => <text key={r.size} x={x(String(r.size))} y={H - m.b + 18} textAnchor="middle" className="tick">{r.circuit ?? r.size.toLocaleString('en-GB')}</text>)}
          <text x={(m.l + W - m.r) / 2} y={H - 4} textAnchor="middle" className="axis-title">{sizeLabel}</text>
          {SERIES.map((s) => (
            <g key={s.key}>
              <path d={rows.map((r, i) => `${i ? 'L' : 'M'}${point(r, s.key).cx},${point(r, s.key).cy}`).join('')} fill="none" stroke={s.color} strokeWidth={2} />
              {rows.map((r) => {
                const p = point(r, s.key);
                return (
                  <g key={r.size} onMouseEnter={() => setHover({ row: r, key: s.key })} onMouseLeave={() => setHover(null)}>
                    <line x1={p.cx} x2={p.cx} y1={y(Math.max(lo, r[s.key].q1Ns))} y2={y(Math.max(lo, r[s.key].q3Ns))} stroke={s.color} strokeWidth={2} />
                    {s.shape === 'circle'
                      ? <circle cx={p.cx} cy={p.cy} r={5} fill={s.color} stroke="var(--paper)" strokeWidth={2} />
                      : <rect x={p.cx - 5} y={p.cy - 5} width={10} height={10} rx={1} fill={s.color} stroke="var(--paper)" strokeWidth={2} />}
                    <rect x={p.cx - 12} y={p.cy - 12} width={24} height={24} fill="transparent" />
                  </g>
                );
              })}
            </g>
          ))}
        </svg>
        {hover && (
          <div className="chart-tip" style={{ left: `${((point(hover.row, hover.key).cx) / W) * 100}%`, top: `${(point(hover.row, hover.key).cy / H) * 100}%` }}>
            <strong>{labels[hover.key === 'a' ? 0 : 1]}</strong>
            <span>{sizeLabel}: {hover.row.circuit ?? hover.row.size.toLocaleString('en-GB')}</span>
            <span>Median {formatNs(hover.row[hover.key].medianNs)} [IQR {formatNs(hover.row[hover.key].q1Ns)}–{formatNs(hover.row[hover.key].q3Ns)}]</span>
          </div>
        )}
      </div>
    </figure>
  );
}
