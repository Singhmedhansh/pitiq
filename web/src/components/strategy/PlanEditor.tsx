'use client';
import { useEffect, useState } from 'react';
import type { Compound, StrategyStint } from '@/engine/types';
import { COMPOUNDS } from '@/engine/types';
import { useRace } from '@/race/RaceProvider';
import { formatRaceClock, formatSeconds } from '@/race/format';
import { StintTimeline } from './StintTimeline';

interface EditorPlan { startLap: number; startTyreAge: number; stints: { compound: Compound; toLap: number }[] }
interface EditorState { current: EditorPlan; undo: EditorPlan[]; redo: EditorPlan[]; undoCapacity: number; ok?: boolean }

const toPairs = (stints: { compound: Compound; toLap: number }[]) => stints.flatMap((s) => [COMPOUNDS.indexOf(s.compound), s.toLap]);
const toTimeline = (plan: EditorPlan): StrategyStint[] =>
  plan.stints.map((s, i) => ({ compound: s.compound, fromLap: i === 0 ? plan.startLap : plan.stints[i - 1].toLap, toLap: s.toLap }));

/** Manual plan editing. Undo history = array stack, redo = linked stack, both in C. */
export function PlanEditor({ carId, totalLaps, startLap, startAge, seed, bestUs }: {
  carId: number; totalLaps: number; startLap: number; startAge: number; seed: { stints: StrategyStint[] } | null; bestUs: number | null;
}) {
  const { call, config } = useRace();
  const [state, setState] = useState<EditorState | null>(null);
  const [evaluation, setEvaluation] = useState<{ valid: boolean; predictedUs: number; reason: string } | null>(null);
  const [message, setMessage] = useState('');

  useEffect(() => {
    if (!seed) return;
    (async () => {
      setState(await call<EditorState>('editorReset', [startLap, startAge, toPairs(seed.stints)]));
    })().catch(() => {});
  }, [seed, startLap, startAge, call]);

  useEffect(() => {
    if (!state) return;
    call<{ valid: boolean; predictedUs: number; reason: string } | null>('evaluatePlan', [carId, toPairs(state.current.stints)])
      .then(setEvaluation).catch(() => setEvaluation(null));
  }, [state, carId, call]);

  if (!state) return <p className="note">Run a search to start editing from its recommendation.</p>;
  const plan = state.current;
  const commit = async (stints: { compound: Compound; toLap: number }[]) => {
    setMessage('');
    setState(await call<EditorState>('editorApply', [plan.startLap, plan.startTyreAge, toPairs(stints)]));
  };
  const setStint = (index: number, patch: Partial<{ compound: Compound; toLap: number }>) =>
    commit(plan.stints.map((s, i) => (i === index ? { ...s, ...patch } : s)));
  const addStop = () => {
    if (plan.stints.length >= 5) return;
    const last = plan.stints[plan.stints.length - 1];
    const prevEnd = plan.stints.length > 1 ? plan.stints[plan.stints.length - 2].toLap : plan.startLap;
    const split = Math.max(prevEnd + 1, Math.round((prevEnd + last.toLap) / 2));
    commit([...plan.stints.slice(0, -1), { ...last, toLap: split }, { compound: last.compound === 'hard' ? 'medium' : 'hard', toLap: totalLaps }]);
  };
  const removeStop = () => {
    if (plan.stints.length < 2) return;
    const kept = plan.stints.slice(0, -1);
    kept[kept.length - 1] = { ...kept[kept.length - 1], toLap: totalLaps };
    commit(kept);
  };
  const undo = async () => setState(await call<EditorState>('editorUndo'));
  const redo = async () => setState(await call<EditorState>('editorRedo'));
  const apply = async () => {
    const ok = await call<boolean>('applyPlan', [carId, toPairs(plan.stints)]);
    setMessage(ok ? `Plan applied to ${config?.drivers[carId].code} in the race.` : 'Not applied: the race has moved past this plan’s start. Run the search again.');
  };
  return (
    <div className="plan-editor">
      <StintTimeline stints={toTimeline(plan)} totalLaps={totalLaps} startLap={plan.startLap} />
      <table className="data stint-table">
        <thead><tr><th>Stint</th><th>Compound</th><th className="r">Laps</th><th className="r">Ends after lap</th></tr></thead>
        <tbody>
          {plan.stints.map((s, i) => {
            const from = i === 0 ? plan.startLap : plan.stints[i - 1].toLap;
            const last = i === plan.stints.length - 1;
            return (
              <tr key={i}>
                <td>{i + 1}{i === 0 && plan.startLap > 0 ? ' (fitted now)' : ''}</td>
                <td>
                  <select aria-label={`Stint ${i + 1} compound`} value={s.compound} disabled={i === 0 && plan.startLap > 0}
                    onChange={(e) => setStint(i, { compound: e.target.value as Compound })}>
                    {COMPOUNDS.map((c) => <option key={c} value={c}>{c}</option>)}
                  </select>
                </td>
                <td className="r num">{s.toLap - from}</td>
                <td className="r">
                  {last ? <span className="num">{totalLaps} (flag)</span> : (
                    <input type="number" aria-label={`Stint ${i + 1} pit lap`} min={from + 1} max={totalLaps - 1} value={s.toLap}
                      onChange={(e) => setStint(i, { toLap: Number(e.target.value) })} style={{ width: 72 }} />
                  )}
                </td>
              </tr>
            );
          })}
        </tbody>
      </table>
      <div className="row-actions">
        <button className="button small" onClick={addStop} disabled={plan.stints.length >= 5}>Add a stop</button>
        <button className="button small" onClick={removeStop} disabled={plan.stints.length < 2}>Remove last stop</button>
        <button className="button small" onClick={undo} disabled={state.undo.length === 0} aria-label="Undo last edit">Undo</button>
        <button className="button small" onClick={redo} disabled={state.redo.length === 0} aria-label="Redo">Redo</button>
        <button className="button small primary" onClick={apply} disabled={!evaluation?.valid}>Apply to race</button>
      </div>
      <p className="evaluation" role="status">
        {evaluation == null ? '' : evaluation.valid
          ? <>Predicted {formatRaceClock(evaluation.predictedUs)} for the remaining laps{bestUs != null ? <>, {formatSeconds(evaluation.predictedUs - bestUs, 2)} slower than the recommendation</> : null}.</>
          : <>Invalid plan: {evaluation.reason.replace(/_/g, ' ')}.</>}
      </p>
      {message && <p className="note" role="status">{message}</p>}
      <div className="stacks">
        <StackView title="Undo stack (array stack)" note={`capacity ${state.undoCapacity}, top first`} plans={state.undo} />
        <StackView title="Redo stack (linked stack)" note="top first" plans={state.redo} />
      </div>
    </div>
  );
}

function StackView({ title, note, plans }: { title: string; note: string; plans: EditorPlan[] }) {
  return (
    <div className="stack-view">
      <h4>{title} <span className="note">{note}</span></h4>
      {plans.length === 0 ? <p className="note">Empty</p> : (
        <ol>
          {plans.slice(0, 6).map((p, i) => (
            <li key={i} className={i === 0 ? 'top' : ''}>{p.stints.map((s) => `${s.compound[0].toUpperCase()}-${s.toLap}`).join(' ')}</li>
          ))}
          {plans.length > 6 && <li className="note">+{plans.length - 6} more</li>}
        </ol>
      )}
    </div>
  );
}
