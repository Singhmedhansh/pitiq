'use client';
import { useEffect, useState } from 'react';
import type { DriverDetail, Frame, RaceConfigJson } from '@/engine/types';
import { useRace } from '@/race/RaceProvider';
import { CompoundBadge } from '@/components/Compound';
import { formatGap, formatLapTime, formatSeconds } from '@/race/format';
import { LapChart } from './LapChart';
import { TelemetryTrend } from './TelemetryTrend';

type Detail = DriverDetail & { laps: [number, number][] };

interface PitNode { id: number; next: number; lap: number; off: string; on: string; offAge: number; stationaryUs: number; lossUs: number; conditions: number }

export function DriverPanel({ frame, config }: { frame: Frame; config: RaceConfigJson }) {
  const { selectedCar, call, revision, lapHistory } = useRace();
  const [detail, setDetail] = useState<Detail | null>(null);
  // Refresh about four times a second (details are heavier than the frame).
  useEffect(() => {
    if (revision % 15 !== 1 && detail?.id === selectedCar) return;
    call<Detail>('driver', [selectedCar]).then(setDetail).catch(() => {});
  }, [revision, selectedCar, call]); // eslint-disable-line react-hooks/exhaustive-deps

  const info = config.drivers[selectedCar];
  const team = config.teams[info.teamId];
  const car = frame.cars.find((c) => c.id === selectedCar);
  if (!detail || detail.id !== selectedCar || !car) return <section className="panel driver-panel"><p className="empty">Loading driver…</p></section>;
  const pitNodes = ((detail.pitHistory as unknown as { nodes: PitNode[] })?.nodes) ?? [];
  const telemetry = detail.telemetry;
  const sectorTimes = telemetry ? telemetry.slots.map((s, i) => ({ s, i })).filter((x) => x.s) : [];
  const ordered = telemetry ? Array.from({ length: telemetry.count }, (_, k) => telemetry.slots[(telemetry.front + k) % telemetry.capacity]) : [];
  return (
    <section className="panel driver-panel" aria-label={`Telemetry for ${info.name}`}>
      <div className="panel-head">
        <h2><span className={`team-bar inline${info.teamId >= 8 ? ' hollow' : ''}`} style={{ '--team': team.colour } as React.CSSProperties} aria-hidden />{info.name}</h2>
        <span className="aside">Car {info.number}, {team.name}</span>
      </div>
      <div className="panel-body driver-grid">
        <dl className="stats">
          <div><dt>Position</dt><dd className="big">P{car.position}</dd></div>
          <div><dt>Gap to leader</dt><dd>{formatGap(car.gapUs, car.lapsDown)}</dd></div>
          <div><dt>Last lap</dt><dd>{formatLapTime(car.lastLapUs)}</dd></div>
          <div><dt>Best lap</dt><dd>{formatLapTime(car.bestLapUs)}</dd></div>
          <div><dt>Tyre</dt><dd className="tyre-cell"><CompoundBadge compound={car.compound} /> {car.tyreAge} laps</dd></div>
          <div><dt>Fuel</dt><dd>{(detail.fuelG / 1000).toFixed(1)} kg</dd></div>
          <div><dt>Model lap now</dt><dd>{detail.expectedLapUs ? formatLapTime(detail.expectedLapUs) : '—'}</dd></div>
          <div><dt>Overtakes</dt><dd>{detail.overtakes}</dd></div>
        </dl>
        <div>
          <h3 className="sub">Lap times <span className="tag simulated">simulated</span></h3>
          <LapChart laps={detail.laps} totalLaps={frame.totalLaps} pitLaps={pitNodes.map((p) => p.lap + 1)} label={`Lap times for ${info.code}`} />
        </div>
        <TelemetryTrend samples={lapHistory.get(selectedCar) ?? []} totalLaps={frame.totalLaps}/>
        <div>
          <h3 className="sub">Last {ordered.length} sector times <span className="note">circular queue, capacity {telemetry?.capacity}</span></h3>
          {sectorTimes.length === 0 ? <p className="note">No sectors yet.</p> : <div className="sector-strip" role="list">
            {ordered.map((slot, k) => slot && (
              <span key={k} role="listitem" className={`sector-chip s${slot.value + 1}`} title={`Sector ${slot.value + 1}`}>
                <span className="s">S{slot.value + 1}</span>{formatSeconds(slot.timeUs, 2)}
              </span>
            ))}
          </div>}
        </div>
        <div>
          <h3 className="sub">Pit stops <span className="note">singly linked list</span></h3>
          {pitNodes.length === 0 ? <p className="note">No stops yet.</p> : (
            <ol className="pit-chain">
              {pitNodes.map((stop) => (
                <li key={stop.id}>
                  <span className="lap">Lap {stop.lap}</span>
                  <CompoundBadge compound={stop.off as 'soft'} /> → <CompoundBadge compound={stop.on as 'soft'} />
                  <span className="num">{formatSeconds(stop.lossUs, 1)}</span>
                  {stop.conditions === 2 && <span className="tag">under SC</span>}
                  {stop.conditions === 1 && <span className="tag">under VSC</span>}
                </li>
              ))}
            </ol>
          )}
          {detail.plan && (
            <p className="note">Plan: {detail.plan.stints.map((s, i) => `${i === 0 ? '' : ' → '}${s.compound} to lap ${s.toLap}`).join('')}</p>
          )}
        </div>
      </div>
    </section>
  );
}
