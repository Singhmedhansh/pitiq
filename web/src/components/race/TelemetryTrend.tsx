'use client';
import { useState } from 'react';
import type { LapPoint } from '@/race/RaceProvider';

/** Samples are actual frame readings; missing laps are not fabricated. */
export function TelemetryTrend({samples,totalLaps}:{samples:LapPoint[];totalLaps:number}) {
  const [metric,setMetric] = useState<'gap'|'tyre'>('gap');
  const values = samples.filter(s => metric === 'tyre' || (s.gapUs >= 0 && s.lapsDown === 0));
  const read = (s:LapPoint) => metric === 'tyre' ? s.tyreAge : s.gapUs/1e6;
  const max = Math.max(1,...values.map(read));
  const x = (lap:number) => 44 + (lap-1)/Math.max(1,totalLaps-1)*458;
  const y = (v:number) => 122-v/max*100;
  return <div className="trend-panel">
    <div className="trend-head"><h3 className="sub">Race trends <span className="tag simulated">sampled</span></h3><div className="segmented" role="group" aria-label="Telemetry metric"><button aria-pressed={metric==='gap'} onClick={()=>setMetric('gap')}>Gap</button><button aria-pressed={metric==='tyre'} onClick={()=>setMetric('tyre')}>Tyre age</button></div></div>
    {values.length < 2 ? <p className="empty">Samples appear as the car completes laps. {metric==='gap'?'Lapped cars are excluded.':''}</p> : <figure className="chart">
      <svg viewBox="0 0 520 150" role="img" aria-label={metric==='gap'?'Sampled gap to leader in seconds':'Sampled tyre age in laps'}>
        {[0,.5,1].map(h=><g key={h}><line x1="44" x2="502" y1={y(h*max)} y2={y(h*max)} stroke="#d9dcdf"/><text x="37" y={y(h*max)+4} textAnchor="end" className="axis">{(h*max).toFixed(metric==='gap'?1:0)}</text></g>)}
        {values.map((s,i)=>{ const prev=values[i-1]; return <g key={s.lap}>{prev && s.lap===prev.lap+1 && <line x1={x(prev.lap)} y1={y(read(prev))} x2={x(s.lap)} y2={y(read(s))} stroke="#59606a" strokeWidth="2"/>}<circle cx={x(s.lap)} cy={y(read(s))} r="3" fill={metric==='tyre'?['#d8262f','#b18400','#59606a'][s.compound] ?? '#59606a':'#2475ae'}><title>Lap {s.lap}: {read(s).toFixed(metric==='gap'?2:0)} {metric==='gap'?'s':'laps'}</title></circle></g>})}
        {[1,Math.ceil(totalLaps/2),totalLaps].map((lap,i)=><text key={i} x={x(lap)} y="142" textAnchor="middle" className="axis">L{lap}</text>)}
      </svg>
      <figcaption className="note">{metric==='gap'?'Seconds behind the leader; lapped cars excluded.':'Tyre age in completed laps; drops after a tyre change.'} Points reflect sampled engine frames, so skipped laps stay blank.</figcaption>
    </figure>}
  </div>;
}
