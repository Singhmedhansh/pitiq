'use client';
import { useRace } from '@/race/RaceProvider';
import { RaceStrip } from '@/components/RaceStrip';
import { CircuitMap } from '@/components/race/CircuitMap';
import { TimingTower } from '@/components/race/TimingTower';
import { EventFeed } from '@/components/race/EventFeed';
import { DriverPanel } from '@/components/race/DriverPanel';
import { Recommendation } from '@/components/race/Recommendation';
import { SetupPanel } from '@/components/race/SetupPanel';
import { EngineError } from '@/components/EngineError';

export default function RaceControlPage() {
  const { status, error, frame, circuit, config, selectedCar, selectCar, log } = useRace();
  const fastest = [...log].reverse().find((e) => e.kind === 'fastest_lap')?.car;
  return (
    <>
      <RaceStrip />
      <div className="page race-page">
        <h1 className="sr-only">Race Control</h1>
        {status === 'error' && <EngineError message={error} />}
        {frame && circuit && config ? (
          <div className="race-layout">
            <TimingTower frame={frame} config={config} selectedCar={selectedCar} onSelect={selectCar} fastestCar={fastest} />
            <section className="panel map-panel" aria-label="Circuit map">
              <div className="panel-head">
                <h2>{circuit.name}</h2>
                <span className="aside">Positions from the engine clock. Click a car to select it.</span>
              </div>
              <CircuitMap circuit={circuit} frame={frame} config={config} selectedCar={selectedCar} onSelect={selectCar} />
              <p className="note map-note">Drivers and teams are fictional; the circuit is a simplified approximate layout; all times are simulated.</p>
            </section>
            <div className="side-column">
              <Recommendation config={config} />
              <SetupPanel />
            </div>
            <DriverPanel frame={frame} config={config} />
            <EventFeed log={log} config={config} />
          </div>
        ) : status !== 'error' && <p className="empty">Loading the C engine (WebAssembly)…</p>}
      </div>
    </>
  );
}
