'use client';
import { useEffect, useRef, useState } from 'react';
import { useReducedMotion } from 'motion/react';
import { useRace } from '@/race/RaceProvider';
import type { TraceJson } from '@/engine/types';

/**
 * Loads one deterministic demonstration trace recorded by the C engine
 * (engine/src/sim/lab_demos.c) and plays it step by step. Autoplay starts only
 * when the explainer scrolls into view, and never when the reader prefers
 * reduced motion: then it waits for the step buttons.
 */
export function useTrace(name: string, intervalMs = 1500) {
  const { status, call } = useRace();
  const reduce = useReducedMotion();
  const [trace, setTrace] = useState<TraceJson | null>(null);
  const [step, setStep] = useState(0);
  const [playing, setPlaying] = useState(false);
  const ref = useRef<HTMLElement | null>(null);
  const started = useRef(false);

  useEffect(() => {
    if (status !== 'ready') return;
    call<{ trace: TraceJson } | null>('demo', [name]).then((r) => r && setTrace(r.trace));
  }, [status, call, name]);

  useEffect(() => {
    if (!ref.current || reduce || !trace) return;
    const observer = new IntersectionObserver(([entry]) => {
      if (entry.isIntersecting && !started.current) { started.current = true; setPlaying(true); }
    }, { threshold: 0.5 });
    observer.observe(ref.current);
    return () => observer.disconnect();
  }, [reduce, trace]);

  const count = trace?.steps.length ?? 0;
  useEffect(() => {
    if (!playing) return;
    if (step >= count - 1) { setPlaying(false); return; }
    const timer = setTimeout(() => setStep((s) => s + 1), intervalMs);
    return () => clearTimeout(timer);
  }, [playing, step, count, intervalMs]);

  return {
    ref, trace, step, count, playing, reduce: !!reduce,
    current: trace?.steps[Math.min(step, count - 1)],
    go: (s: number) => { setPlaying(false); setStep(Math.max(0, Math.min(count - 1, s))); },
    toggle: () => { if (step >= count - 1) setStep(0); setPlaying((p) => !p); },
  };
}
