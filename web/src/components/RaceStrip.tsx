'use client';
import { useRace, SPEEDS } from '@/race/RaceProvider';
import { formatRaceClock, WEATHER } from '@/race/format';

export function flagOf(neutral: number, chequered: boolean): 'green' | 'sc' | 'vsc' | 'chequered' {
  if (chequered) return 'chequered';
  return neutral === 2 ? 'sc' : neutral === 1 ? 'vsc' : 'green';
}

const FLAG_TEXT = { green: 'Green flag', sc: 'Safety car', vsc: 'Virtual safety car', chequered: 'Chequered flag' };

export function RaceStrip({ controls = true }: { controls?: boolean }) {
  const { frame, circuit, setup, playing, setPlaying, speed, setSpeed, step, status } = useRace();
  if (!frame || !circuit) {
    return <div className="race-strip" data-flag="green"><span className="muted">{status === 'error' ? 'Engine unavailable' : 'Loading the C engine…'}</span></div>;
  }
  const flag = flagOf(frame.neutral, frame.chequered);
  const lap = Math.min(frame.leaderLaps + (frame.chequered ? 0 : 1), frame.totalLaps);
  return (
    <div className="race-strip" data-flag={flag} role="region" aria-label="Race status">
      <div className="strip-item strip-lap"><span className="label">Lap</span><strong>{lap}</strong><span className="muted">/ {frame.totalLaps}</span></div>
      <div className="strip-item"><span className="flag-chip" data-flag={flag} aria-live="polite"><span className="dot" aria-hidden />{frame.finished ? 'Race finished' : FLAG_TEXT[flag]}</span></div>
      <div className="strip-item"><span className="label">Race time</span><strong>{formatRaceClock(frame.clockUs)}</strong></div>
      <div className="strip-item"><span className="label">Track</span><strong>{WEATHER[frame.weather]}</strong></div>
      <div className="strip-item"><span className="label">{circuit.name}</span></div>
      <div className="strip-item"><span className="label">Seed</span><strong>{setup.seed}</strong></div>
      {controls && (
        <div className="strip-controls">
          <button className="button primary" onClick={() => setPlaying(!playing)} disabled={frame.finished} aria-label={playing ? 'Pause race' : 'Play race'}>
            {playing ? 'Pause' : 'Play'}
          </button>
          <button className="button" onClick={() => step('lap', 1)} disabled={frame.finished}>Next lap</button>
          <label className="strip-item"><span className="label">Speed</span>
            <select value={speed} onChange={(e) => setSpeed(Number(e.target.value))} aria-label="Simulation speed">
              {SPEEDS.map((s) => <option key={s} value={s}>{s}×</option>)}
            </select>
          </label>
        </div>
      )}
    </div>
  );
}
