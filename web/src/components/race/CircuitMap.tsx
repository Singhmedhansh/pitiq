'use client';
import { useMemo } from 'react';
import type { CircuitJson, Frame, RaceConfigJson } from '@/engine/types';
import { carPoint, outlinePath, sectorPath } from '@/race/geometry';

const SECTOR_TINT = ['#1f2328', '#59606a', '#8b9097'];

interface Props {
  circuit: CircuitJson;
  frame: Frame | null;
  config: RaceConfigJson | null;
  selectedCar?: number;
  onSelect?: (carId: number) => void;
  compact?: boolean;
  showVertices?: boolean;
  highlightVertices?: Map<number, string>;
  title?: string;
}

/** Circuit drawing with cars placed from engine state (sector + scheduled sector end). */
export function CircuitMap({ circuit, frame, config, selectedCar, onSelect, compact, showVertices, highlightVertices, title }: Props) {
  const outline = useMemo(() => outlinePath(circuit.outline), [circuit]);
  const pit = useMemo(() => outlinePath(circuit.pitLane, false), [circuit]);
  const sectors = useMemo(() => circuit.sectors.map((_, i) => sectorPath(circuit, i)), [circuit]);
  const teamOf = (carId: number) => config?.drivers[carId]?.teamId ?? 0;
  const leader = frame?.cars[0]?.id;
  const label = title ?? `${circuit.name}: simplified approximate layout`;
  const sectorLines = circuit.sectors.map((s) => s.startM);

  return (
    <svg viewBox="40 60 940 900" className="circuit-map" role="img" aria-label={label}>
      <title>{label}</title>
      <path d={outline} fill="none" stroke="var(--tarmac-100)" strokeWidth={compact ? 26 : 30} strokeLinejoin="round" />
      {sectors.map((d, i) => (
        <path key={i} d={d} fill="none" stroke={SECTOR_TINT[i]} strokeWidth={compact ? 3 : 4} strokeLinejoin="round" strokeLinecap="round" />
      ))}
      <path d={pit} fill="none" stroke="var(--graphite-600)" strokeWidth={2} strokeDasharray="6 5" />
      {!compact && sectorLines.map((_, i) => {
        const v = circuit.graph.vertices.find((vx) => vx.type === 'sector_line' && (i === 0 ? vx.name.startsWith('Start') : vx.name.includes(`Sector ${i}`)));
        if (!v) return null;
        return (
          <g key={`s${i}`}>
            <circle cx={v.x} cy={v.y} r={5} fill="var(--paper)" stroke="var(--graphite-900)" strokeWidth={2} />
            <text x={v.x + 10} y={v.y - 10} className="map-label">{i === 0 ? 'Start / finish' : `S${i} | S${i + 1}`}</text>
          </g>
        );
      })}
      {showVertices && circuit.graph.vertices.map((v) => (
        <g key={v.id}>
          <circle cx={v.x} cy={v.y} r={11} fill={highlightVertices?.get(v.id) ?? 'var(--paper)'} stroke="var(--graphite-900)" strokeWidth={1.5} />
          <text x={v.x} y={v.y + 4} textAnchor="middle" className="map-vertex">{v.id}</text>
        </g>
      ))}
      {frame && frame.cars.filter((car) => car.status === 0).slice().reverse().map((car) => {
        const p = carPoint(circuit, car, frame.clockUs);
        const team = config?.teams[teamOf(car.id)];
        const hollow = teamOf(car.id) >= 8;
        const isSelected = car.id === selectedCar;
        const code = config?.drivers[car.id]?.code ?? String(car.id);
        const r = compact ? 7 : 9;
        return (
          <g key={car.id} className="car" transform={`translate(${p.x.toFixed(1)} ${p.y.toFixed(1)})`}
             onClick={onSelect ? () => onSelect(car.id) : undefined} style={{ cursor: onSelect ? 'pointer' : undefined }}>
            <circle r={r + 2.5} fill="var(--paper)" />
            <circle r={r} fill={hollow ? 'var(--paper)' : team?.colour} stroke={team?.colour} strokeWidth={hollow ? 3.5 : 0} />
            {isSelected && <circle r={r + 6} fill="none" stroke="var(--racing-red)" strokeWidth={2.5} />}
            {(!compact || car.id === leader) && (isSelected || car.id === leader || !compact) && (
              <text x={r + 5} y={4} className={isSelected ? 'car-label selected' : 'car-label'}>{code}</text>
            )}
            <title>{`P${car.position} ${code}${car.inPitLane ? ' (pit lane)' : ''}`}</title>
          </g>
        );
      })}
    </svg>
  );
}
