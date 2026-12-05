export interface Measurement {
  label: string; medianNs: number; q1Ns: number; q3Ns: number; repetitionsPerSample: number; allocationsPerRun: number; result: number;
  ops: { comparisons: number; pointerWrites: number; elementMoves: number; nodeVisits: number; probes: number; rotations: number; allocations: number };
}
export interface BenchRow {
  case: string; size: number; samples: number; warmups: number; ok: boolean; leakedAllocations: number;
  a: Measurement; b: Measurement; insertA?: Measurement; insertB?: Measurement;
  operations?: number; sameAnswers?: boolean; heightA?: number; heightB?: number; loadFactorPermille?: number; longestChain?: number;
  compactions?: number; circuit?: string; predictedA?: number; predictedB?: number; predictedGainUs?: number | null; nodesGenerated?: number;
  strategiesEvaluated?: number; searchStatus?: string; bestPlan?: string; fixedPlan?: string;
}
export interface BenchCaseInfo { key: string; title: string; complexityA: string; complexityB: string; sizeLabel: string; sizes: number[] }

export function formatNs(ns: number): string {
  if (ns >= 1e9) return `${(ns / 1e9).toPrecision(3)} s`;
  if (ns >= 1e6) return `${(ns / 1e6).toPrecision(3)} ms`;
  if (ns >= 1e3) return `${(ns / 1e3).toPrecision(3)} µs`;
  return `${Math.round(ns)} ns`;
}
export function opsOf(m: Measurement): number {
  return m.ops.comparisons + m.ops.nodeVisits + m.ops.elementMoves + m.ops.probes;
}
