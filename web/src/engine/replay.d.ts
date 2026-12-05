import type { RaceSetup } from './types';
export interface Intervention { at: number; clockUs: number; kind: 'force' | 'plan'; code?: number; car: number; pairs?: number[] }
export interface ReplayTarget { eventsProcessed: number; clockUs: number }
export interface ReplayInfo extends ReplayTarget { setup: RaceSetup | null; interventions: Intervention[] }
// eslint-disable-next-line @typescript-eslint/no-explicit-any
export function flags(setup: RaceSetup): number;
// eslint-disable-next-line @typescript-eslint/no-explicit-any
export function replay(engine: any, race: number, target: ReplayTarget, interventions: Intervention[], alreadyApplied?: number): void;
// eslint-disable-next-line @typescript-eslint/no-explicit-any
export function clockOf(engine: any, race: number): number;
