'use client';
import { useMemo, useState } from 'react';
import type { CircuitJson, Frame, RaceConfigJson } from '@/engine/types';
import { carPoint, circuitViewBox, outlinePath, sectorPath } from '@/race/geometry';

const SECTOR_TINT = ['#2475ae', '#1b7f4b', '#7854a5'];
interface Props {
  circuit: CircuitJson; frame: Frame | null; config: RaceConfigJson | null;
  selectedCar?: number; onSelect?: (carId: number) => void; compact?: boolean;
  showVertices?: boolean; highlightVertices?: Map<number, string>; title?: string;
}

export function CircuitMap({ circuit, frame, config, selectedCar, onSelect, compact, showVertices, highlightVertices, title }: Props) {
  const [allLabels, setAllLabels] = useState(false);
  const outline = useMemo(() => outlinePath(circuit.outline), [circuit]);
  const pit = useMemo(() => outlinePath(circuit.pitLane, false), [circuit]);
  const sectors = useMemo(() => circuit.sectors.map((_, i) => sectorPath(circuit, i)), [circuit]);
  const leader = frame?.cars.find(c => c.position === 1)?.id;
  const label = title ?? `${circuit.name}: simplified approximate layout`;
  const start = circuit.outline[0], next = circuit.outline[1];
  const angle = Math.atan2(next[1]-start[1], next[0]-start[0])*180/Math.PI;
  const visible = frame?.cars.filter(car => car.status === 0) ?? [];
  // Render the selected car last so it remains visible on a tightly packed grid.
  const cars = [...visible].reverse().sort((a,b) => Number(a.id === selectedCar)-Number(b.id === selectedCar));
  return (
    <div className={`circuit-stage${compact ? ' compact' : ''}`}>
      {!compact && <div className="map-tools">
        <span className="map-fact"><strong>{(circuit.lengthM/1000).toFixed(3)} km</strong> · {circuit.country}</span>
        <button className="button small" aria-pressed={allLabels} onClick={() => setAllLabels(v => !v)}>{allLabels ? 'Focus labels' : 'Show all drivers'}</button>
      </div>}
      <svg viewBox={circuitViewBox(circuit, compact ? 55 : 85)} className="circuit-map" role="img" aria-label={label}>
        <title>{label}</title>
        {/* Layered road, edge and centre line use the same engine-defined geometry. */}
        <path d={outline} fill="none" stroke="#dce0df" strokeWidth={38} strokeLinejoin="round" />
        {sectors.map((d,i) => <path key={i} d={d} fill="none" stroke={SECTOR_TINT[i]} strokeWidth={29} strokeLinejoin="round" />)}
        <path d={outline} fill="none" stroke="#303842" strokeWidth={22} strokeLinejoin="round" />
        <path d={outline} fill="none" stroke="#69727c" strokeWidth={1.5} strokeDasharray="5 10" />
        <path d={pit} fill="none" stroke="#b6bdc4" strokeWidth={12} strokeLinecap="round" strokeLinejoin="round" />
        <path d={pit} fill="none" stroke="#59606a" strokeWidth={2} strokeDasharray="7 6" />
        <g transform={`translate(${start[0]} ${start[1]}) rotate(${angle})`}>
          {Array.from({length: 8}, (_,i) => <rect key={i} x={i%2 ? 0 : -5} y={-12 + Math.floor(i/2)*6} width={5} height={6} fill={i%3 === 0 ? '#1f2328' : '#fff'}/>)}
          <path d="M 18 -20 H 40 L 32 -26 M 40 -20 L 32 -14" stroke="#59606a" strokeWidth="2" fill="none"/>
        </g>
        {!compact && circuit.graph.vertices.filter(v => v.type === 'sector_line').map((v, i) => (
          <g key={v.id}>
            <circle cx={v.x} cy={v.y} r={6} fill="#fff" stroke="#303842" strokeWidth={2}/>
            <text x={v.x + 10} y={v.y - 16} className="map-label">{i === 0 ? 'Start / finish' : `S${i} / S${i + 1}`}</text>
          </g>
        ))}
        {!compact && <text x={circuit.pitLane[2]?.[0]} y={(circuit.pitLane[2]?.[1] ?? 0)+25} className="map-label" textAnchor="middle">Pit lane</text>}
        {showVertices && circuit.graph.vertices.map(v => (
          <g key={v.id}><circle cx={v.x} cy={v.y} r={11} fill={highlightVertices?.get(v.id) ?? '#fff'} stroke="#303842" strokeWidth={1.5}/><text x={v.x} y={v.y+4} textAnchor="middle" className="map-vertex">{v.id}</text></g>
        ))}
        {frame && cars.map(car => {
          const p = carPoint(circuit, car, frame.clockUs);
          const team = config?.teams[config.drivers[car.id]?.teamId ?? 0];
          const isSelected = car.id === selectedCar;
          const code = config?.drivers[car.id]?.code ?? String(car.id);
          const r = compact ? 8 : 10;
          return <g key={car.id} className="car" transform={`translate(${p.x.toFixed(1)} ${p.y.toFixed(1)})`} onClick={onSelect ? () => onSelect(car.id) : undefined} style={{cursor:onSelect?'pointer':undefined}}>
            <circle r={r+2} fill="#fff"/>
            <circle r={r} fill={team?.colour ?? '#59606a'} stroke="#303842" strokeWidth={1}/>
            {isSelected && <circle r={r+6} fill="none" stroke="#c81e2b" strokeWidth={3}/>}
            {(isSelected || car.id === leader || (!compact && allLabels)) && <text x={r+7} y={-8} className={isSelected?'car-label selected':'car-label'}>{code}</text>}
            <title>{`P${car.position} ${code}${car.inPitLane?' (pit lane)':''}`}</title>
          </g>;
        })}
      </svg>
      {!compact && <div className="map-legend">{SECTOR_TINT.map((colour,i) => <span key={i}><i style={{background:colour}}/>Sector {i+1}</span>)}<span><i className="pit-key"/>Pit lane</span><span><i className="selected-key"/>Selected car</span></div>}
    </div>
  );
}
