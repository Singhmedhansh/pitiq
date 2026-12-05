'use client';
// Holds the one race shared by every page, so the DSA Laboratory shows the
// same structures the Race Control page is animating. The race itself lives
// in the simulation worker (C engine in WebAssembly); this file only asks it
// to advance and keeps the latest frame and event log for React.
import { createContext, useCallback, useContext, useEffect, useMemo, useRef, useState } from 'react';
import { simClient } from '@/engine/client';
import { readFrame } from '@/engine/layout';
import type { CircuitJson, Frame, LogEntry, RaceConfigJson, RaceSetup } from '@/engine/types';

export const DEFAULT_SETUP: RaceSetup = {
  seed: 2026, circuitId: 0, laps: 0, cars: 22, incidents: true, weather: true, retirements: true,
};
export const SPEEDS = [1, 2, 4, 8, 16, 32, 64];

interface EngineInfo {
  sourceHashes: Record<string, string>;
  demos: { name: string; title: string }[];
  crossOriginIsolated: boolean;
}

export interface LapPoint { lap: number; us: number; compound: number; pit: boolean; gapUs: number; lapsDown: number; tyreAge: number }

interface RaceContextValue {
  status: 'loading' | 'ready' | 'error';
  error: string | null;
  engineInfo: EngineInfo | null;
  setup: RaceSetup;
  config: RaceConfigJson | null;
  circuit: CircuitJson | null;
  frame: Frame | null;
  log: LogEntry[];
  playing: boolean;
  speed: number;
  selectedCar: number;
  revision: number;            // increases whenever the race state changes
  lapHistory: Map<number, LapPoint[]>;   // completed laps per car, read from engine frames
  newRace: (setup: RaceSetup) => Promise<void>;
  setPlaying: (playing: boolean) => void;
  setSpeed: (speed: number) => void;
  step: (kind: 'lap' | 'events' | 'end', count?: number) => Promise<void>;
  force: (kind: 'sc' | 'vsc' | 'rain' | 'retire', carId?: number) => Promise<boolean>;
  selectCar: (carId: number) => void;
  call: <T>(method: string, args?: unknown[]) => Promise<T>;
}

const RaceContext = createContext<RaceContextValue | null>(null);
const LOG_KEEP = 600;

export function RaceProvider({ children }: { children: React.ReactNode }) {
  const [status, setStatus] = useState<'loading' | 'ready' | 'error'>('loading');
  const [error, setError] = useState<string | null>(null);
  const [engineInfo, setEngineInfo] = useState<EngineInfo | null>(null);
  const [setup, setSetup] = useState<RaceSetup>(DEFAULT_SETUP);
  const [config, setConfig] = useState<RaceConfigJson | null>(null);
  const [circuit, setCircuit] = useState<CircuitJson | null>(null);
  const [frame, setFrame] = useState<Frame | null>(null);
  const [log, setLog] = useState<LogEntry[]>([]);
  const [playing, setPlayingState] = useState(false);
  const [speed, setSpeed] = useState(8);
  const [selectedCar, setSelectedCar] = useState(0);
  const [revision, setRevision] = useState(0);
  const logCount = useRef(0);
  const lapHistory = useRef(new Map<number, LapPoint[]>());
  const busy = useRef(false);
  const playingRef = useRef(false);
  const speedRef = useRef(speed);
  speedRef.current = speed;

  const apply = useCallback((message: { frameBuffer: ArrayBuffer; log: LogEntry[] }) => {
    const next = readFrame(message.frameBuffer);
    for (const car of next.cars) {
      const laps = lapHistory.current.get(car.id) ?? [];
      const last = laps[laps.length - 1];
      if (car.lapsCompleted > 0 && (!last || last.lap < car.lapsCompleted) && car.lastLapUs > 0) {
        laps.push({ lap: car.lapsCompleted, us: car.lastLapUs, compound: car.compound, pit: car.inPitLane, gapUs: car.gapUs, lapsDown: car.lapsDown, tyreAge: car.tyreAge });
        lapHistory.current.set(car.id, laps);
      }
    }
    setFrame(next);
    if (message.log.length > 0) {
      logCount.current = message.log[message.log.length - 1].index + 1;
      setLog((previous) => [...previous, ...message.log].slice(-LOG_KEEP));
    }
    if (next.finished) {
      playingRef.current = false;
      setPlayingState(false);
    }
    setRevision((r) => r + 1);
  }, []);

  const newRace = useCallback(async (next: RaceSetup) => {
    busy.current = true;
    try {
      const result = await simClient().call<{ config: RaceConfigJson; circuit: CircuitJson; frameBuffer: ArrayBuffer; log: LogEntry[] }>('createRace', [next]);
      setSetup(next);
      setConfig(result.config);
      setCircuit(result.circuit);
      setLog([]);
      logCount.current = 0;
      lapHistory.current = new Map();
      apply(result);
      setSelectedCar(0);
    } finally {
      busy.current = false;
    }
  }, [apply]);

  useEffect(() => {
    let cancelled = false;
    simClient().call<EngineInfo>('init')
      .then((info) => {
        if (cancelled) return;
        setEngineInfo(info);
        return newRace(DEFAULT_SETUP).then(() => setStatus('ready'));
      })
      .catch((reason: Error) => {
        if (cancelled) return;
        setError(reason.message);
        setStatus('error');
      });
    return () => { cancelled = true; };
  }, [newRace]);

  // Animation loop: advance simulated time by real time x speed.
  useEffect(() => {
    let handle = 0;
    let last = performance.now();
    const loop = (now: number) => {
      const elapsed = Math.min(now - last, 100);   // a hidden tab must not jump the race
      last = now;
      if (playingRef.current && !busy.current) {
        busy.current = true;
        simClient().call<{ frameBuffer: ArrayBuffer; log: LogEntry[] }>('tick', [elapsed * 1000 * speedRef.current, logCount.current])
          .then(apply)
          .catch((reason: Error) => {
            // Stop the clock and show the problem instead of retrying every frame.
            playingRef.current = false;
            setPlayingState(false);
            setError(reason.message);
            setStatus('error');
          })
          .finally(() => { busy.current = false; });
      }
      handle = requestAnimationFrame(loop);
    };
    handle = requestAnimationFrame(loop);
    return () => cancelAnimationFrame(handle);
  }, [apply]);

  const setPlaying = useCallback((value: boolean) => {
    playingRef.current = value;
    setPlayingState(value);
  }, []);

  const step = useCallback(async (kind: 'lap' | 'events' | 'end', count = 1) => {
    while (busy.current) await new Promise((r) => setTimeout(r, 5));
    busy.current = true;
    try {
      apply(await simClient().call('step', [kind, count, logCount.current]));
    } finally {
      busy.current = false;
    }
  }, [apply]);

  const force = useCallback(async (kind: 'sc' | 'vsc' | 'rain' | 'retire', carId = 0) => {
    const code = { sc: 0, vsc: 1, rain: 2, retire: 3 }[kind];
    const ok = await simClient().call<boolean>('force', [code, carId]);
    if (ok && !playingRef.current) await step('events', 1);
    return ok;
  }, [step]);

  const call = useCallback(<T,>(method: string, args: unknown[] = []) => simClient().call<T>(method, args), []);

  const value = useMemo<RaceContextValue>(() => ({
    status, error, engineInfo, setup, config, circuit, frame, log, playing, speed, selectedCar, revision,
    lapHistory: lapHistory.current, newRace, setPlaying, setSpeed, step, force, selectCar: setSelectedCar, call,
  }), [status, error, engineInfo, setup, config, circuit, frame, log, playing, speed, selectedCar, revision,
    newRace, setPlaying, step, force, call]);

  return <RaceContext.Provider value={value}>{children}</RaceContext.Provider>;
}

export function useRace(): RaceContextValue {
  const value = useContext(RaceContext);
  if (!value) throw new Error('useRace must be used inside RaceProvider');
  return value;
}
