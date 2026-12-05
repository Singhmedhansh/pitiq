'use client';
import { useState } from 'react';
import { useRace } from '@/race/RaceProvider';
import type { RaceSetup } from '@/engine/types';

const CIRCUITS = [
  { id: 0, name: 'Monza', laps: 53 },
  { id: 1, name: 'Silverstone', laps: 52 },
  { id: 2, name: 'Monaco', laps: 78 },
];

export function SetupPanel() {
  const { setup, newRace, setPlaying, force, selectedCar, config, frame, step } = useRace();
  const [draft, setDraft] = useState<RaceSetup>(setup);
  const [message, setMessage] = useState('');
  const update = (patch: Partial<RaceSetup>) => setDraft((d) => ({ ...d, ...patch }));
  const start = async () => {
    setPlaying(false);
    await newRace(draft);
    setMessage(`New race: seed ${draft.seed}.`);
  };
  const trigger = async (kind: 'sc' | 'vsc' | 'rain' | 'retire') => {
    const ok = await force(kind, selectedCar);
    const names = { sc: 'Safety car', vsc: 'Virtual safety car', rain: 'Rain', retire: `${config?.drivers[selectedCar].code} retirement` };
    setMessage(ok ? `${names[kind]} requested.` : `${names[kind]} is not possible right now.`);
  };
  const circuit = CIRCUITS[draft.circuitId];
  return (
    <section className="panel setup" aria-label="Race setup">
      <div className="panel-head"><h2>Race setup</h2><span className="aside">Same seed, same race</span></div>
      <div className="panel-body setup-grid">
        <label className="field">Circuit
          <select value={draft.circuitId} onChange={(e) => update({ circuitId: Number(e.target.value), laps: 0 })}>
            {CIRCUITS.map((c) => <option key={c.id} value={c.id}>{c.name}</option>)}
          </select>
        </label>
        <label className="field">Laps
          <input type="number" min={5} max={100} value={draft.laps || circuit.laps} onChange={(e) => update({ laps: Number(e.target.value) })} />
        </label>
        <label className="field">Cars
          <input type="number" min={2} max={22} value={draft.cars} onChange={(e) => update({ cars: Number(e.target.value) })} />
        </label>
        <label className="field">Seed
          <input type="number" min={0} value={draft.seed} onChange={(e) => update({ seed: Number(e.target.value) })} />
        </label>
        <div className="checks">
          <label className="check"><input type="checkbox" checked={draft.incidents} onChange={(e) => update({ incidents: e.target.checked })} />Incidents</label>
          <label className="check"><input type="checkbox" checked={draft.weather} onChange={(e) => update({ weather: e.target.checked })} />Weather changes</label>
          <label className="check"><input type="checkbox" checked={draft.retirements} onChange={(e) => update({ retirements: e.target.checked })} />Retirements</label>
        </div>
        <div className="row-actions">
          <button className="button primary" onClick={start}>Start new race</button>
          <button className="button" onClick={() => newRace(setup)}>Restart this race</button>
          <button className="button" onClick={() => step('end')} disabled={frame?.finished}>Run to finish</button>
        </div>
        <div className="row-actions">
          <span className="note">Race control:</span>
          <button className="button small" onClick={() => trigger('sc')}>Safety car</button>
          <button className="button small" onClick={() => trigger('vsc')}>VSC</button>
          <button className="button small" onClick={() => trigger('rain')}>Rain</button>
          <button className="button small" onClick={() => trigger('retire')}>Retire {config?.drivers[selectedCar]?.code}</button>
        </div>
        {message && <p className="note" role="status">{message}</p>}
      </div>
    </section>
  );
}
