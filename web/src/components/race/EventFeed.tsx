'use client';
import type { LogEntry, RaceConfigJson } from '@/engine/types';
import { formatRaceClock, WEATHER, COMPOUND_FROM_INDEX } from '@/race/format';

export function describeEvent(entry: LogEntry, config: RaceConfigJson | null): string {
  const code = (id: number) => (id >= 0 ? config?.drivers[id]?.code ?? `#${id}` : '');
  switch (entry.kind) {
    case 'overtake': return entry.value ? `${code(entry.car)} passes ${code(entry.other)} during a pit stop` : `${code(entry.car)} passes ${code(entry.other)}`;
    case 'pit': return `${code(entry.car)} pits for ${COMPOUND_FROM_INDEX[entry.value]} tyres`;
    case 'safety_car': return `Safety car deployed`;
    case 'safety_car_in': return 'Safety car in: racing resumes';
    case 'vsc': return 'Virtual safety car deployed';
    case 'vsc_end': return 'Virtual safety car ends';
    case 'weather': return `Track now ${WEATHER[entry.value].toLowerCase()}`;
    case 'retirement': return `${code(entry.car)} retires`;
    case 'fastest_lap': return `Fastest lap: ${code(entry.car)} on lap ${entry.value}`;
    case 'strategy': return entry.value > 0 ? `${code(entry.car)} changes plan: next stop lap ${entry.value}` : `${code(entry.car)} changes plan: no more stops`;
    case 'chequered': return `Chequered flag: ${code(entry.car)} wins`;
    case 'finish': return `${code(entry.car)} finishes`;
    case 'start': return `Lights out: ${entry.value} laps`;
    default: return entry.kind;
  }
}

const IMPORTANT = new Set(['safety_car', 'safety_car_in', 'vsc', 'vsc_end', 'weather', 'retirement', 'chequered']);

export function EventFeed({ log, config, filterCar }: { log: LogEntry[]; config: RaceConfigJson | null; filterCar?: number | null }) {
  const entries = log.filter((e) => filterCar == null || e.car === filterCar || e.other === filterCar).slice(-60).reverse();
  return (
    <section className="panel feed" aria-label="Race events">
      <div className="panel-head">
        <h2>Race events</h2>
        <span className="aside">Order set by the priority queue</span>
      </div>
      {entries.length === 0 ? <p className="empty">Nothing has happened yet. Press Play.</p> : (
        <ol className="feed-list" aria-live="polite" aria-relevant="additions">
          {entries.map((entry) => (
            <li key={entry.index} className={`feed-item kind-${entry.kind}${IMPORTANT.has(entry.kind) ? ' important' : ''}`}>
              <span className="when num"><span className="lap">L{Math.max(1, entry.lap)}</span>{formatRaceClock(entry.timeUs)}</span>
              <span className="what">{describeEvent(entry, config)}</span>
            </li>
          ))}
        </ol>
      )}
    </section>
  );
}
