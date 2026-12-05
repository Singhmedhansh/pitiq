'use client';
import { motion, useReducedMotion } from 'motion/react';
import { useState } from 'react';
import type { Frame, RaceConfigJson } from '@/engine/types';
import { CompoundBadge } from '@/components/Compound';
import { formatGap } from '@/race/format';

interface Props { frame: Frame; config: RaceConfigJson; selectedCar: number; onSelect: (id: number) => void; fastestCar?: number }

/** The timing tower. Order = the engine's doubly linked list of standings. */
export function TimingTower({ frame, config, selectedCar, onSelect, fastestCar }: Props) {
  const [mode, setMode] = useState<'interval' | 'leader'>('interval');
  const reduce = useReducedMotion();
  return (
    <section className="panel tower" aria-label="Timing tower">
      <div className="panel-head">
        <h2>Timing</h2>
        <div className="segmented" role="group" aria-label="Gap shown">
          <button aria-pressed={mode === 'interval'} onClick={() => setMode('interval')}>Interval</button>
          <button aria-pressed={mode === 'leader'} onClick={() => setMode('leader')}>To leader</button>
        </div>
      </div>
      <div className="tower-columns" aria-hidden><span>Pos</span><span/><span>Driver</span><span>Gap</span><span>Tyre</span><span>Stops</span></div>
      <ol className="tower-list">
        {frame.cars.map((car) => {
          const driver = config.drivers[car.id];
          const team = config.teams[driver.teamId];
          const out = car.status === 2;
          const gap = car.position === 1 ? (car.status === 1 ? 'Finished' : 'Leader')
            : mode === 'leader' ? formatGap(car.gapUs, car.lapsDown) : formatGap(car.intervalUs, car.lapsDown);
          return (
            <motion.li key={car.id} layout={reduce ? false : 'position'} transition={{ duration: 0.24, ease: 'easeOut' }}
              className={`tower-row${car.id === selectedCar ? ' selected' : ''}${out ? ' out' : ''}`}>
              <button onClick={() => onSelect(car.id)} aria-pressed={car.id === selectedCar}>
                <span className="pos">{car.position}</span>
                <span className={`team-bar${driver.teamId >= 8 ? ' hollow' : ''}`} style={{ '--team': team.colour } as React.CSSProperties} aria-hidden />
                <span className="drv">{driver.code}</span><span className="sr-only">{driver.name}</span>
                <span className="gap num">{out ? 'Out' : car.inPitLane ? 'In pit' : gap}</span>
                <span className="tyre"><CompoundBadge compound={car.compound} /><span className="age num">{car.tyreAge}</span></span>
                <span className="stops num" title="Pit stops">{car.pitStops}</span>
                {fastestCar === car.id && <span className="fastest" title="Fastest lap" aria-label="Fastest lap" />}
              </button>
            </motion.li>
          );
        })}
      </ol>
    </section>
  );
}
