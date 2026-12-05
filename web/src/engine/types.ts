// Shapes of the JSON the C engine returns. Field names match pitiq_api.c.

export type Compound = 'soft' | 'medium' | 'hard';
export const COMPOUNDS: Compound[] = ['soft', 'medium', 'hard'];
export const COMPOUND_LETTER: Record<Compound, string> = { soft: 'S', medium: 'M', hard: 'H' };

export interface RaceSetup {
  seed: number;
  circuitId: number;
  laps: number;        // 0 = circuit default
  cars: number;
  incidents: boolean;
  weather: boolean;
  retirements: boolean;
}

export interface TeamInfo { id: number; code: string; name: string; colour: string }
export interface DriverInfo {
  id: number; code: string; name: string; number: number; teamId: number; grid: number;
  paceOffsetUs: number; consistencyUs: number;
}
export interface RaceConfigJson {
  seed: number; circuitId: number; laps: number; carCount: number;
  incidents: boolean; weatherChanges: boolean; retirements: boolean;
  teams: TeamInfo[]; drivers: DriverInfo[];
}

export interface CircuitJson {
  id: number; key: string; name: string; country: string; lengthM: number; defaultLaps: number;
  baseLapUs: number; pitLaneUs: number; overtakeDifficultyUs: number; abrasivenessPermille: number;
  outline: [number, number][]; outlineDistanceM: number[]; pitLane: [number, number][];
  pitEntryIndex: number; pitExitIndex: number;
  sectors: { startM: number; lengthM: number }[];
  sectorList: ListSnapshot;
  graph: GraphJson; matrix: { kind: 'graph_matrix'; vertexCount: number; rows: number[][] };
  startVertex: number; pitEntryVertex: number; pitBoxVertex: number; pitExitVertex: number;
}
export interface GraphJson {
  kind: 'graph_list'; vertexCount: number; edgeCount: number;
  vertices: { id: number; name: string; type: string; x: number; y: number;
    edges: { to: number; lengthM: number; type: string }[] }[];
}

export interface FrameCar {
  id: number; position: number; status: number; lapsCompleted: number; sectorIndex: number;
  compound: number; tyreAge: number; inPitLane: boolean; pitStops: number; lapsDown: number;
  sectorStartUs: number; sectorEndUs: number; gapUs: number; intervalUs: number;
  lastLapUs: number; bestLapUs: number;
}
export interface Frame {
  clockUs: number; nextEventUs: number; eventsProcessed: number; leaderLaps: number; totalLaps: number;
  weather: number; neutral: number; carCount: number; finished: boolean; chequered: boolean; logCount: number;
  cars: FrameCar[];
}

export interface LogEntry {
  index: number; timeUs: number; lap: number; kind: string; car: number; other: number; value: number;
  eventClass: number; sequence: number;
}

export interface DriverDetail {
  id: number; code: string; position: number; status: string; laps: number; lapsDown: number; sector: number;
  compound: Compound; tyreAge: number; fuelG: number; inPitLane: boolean; pitStops: number;
  gapUs: number; intervalUs: number; lastLapUs: number; bestLapUs: number; overtakes: number;
  plan?: { nextStint: number; stints: { compound: Compound; toLap: number }[] };
  pitHistory?: ListSnapshot;
  telemetry?: CircularQueueSnapshot;
  expectedLapUs?: number;
}

export interface ListSnapshot { kind: string; size: number; [key: string]: unknown }
export interface CircularQueueSnapshot {
  kind: 'circular_queue'; capacity: number; front: number; count: number; rear: number; overwritten: number;
  slots: ({ slot: number; value: number; timeUs: number } | null)[];
}

export interface StrategyStint { compound: Compound; fromLap: number; toLap: number }
export interface StrategyResultJson {
  status: 'running' | 'exhaustive_within_constraints' | 'budget_limited_best_found' | 'failed';
  nodesGenerated: number; nodesExpanded: number; strategiesEvaluated: number; nodeBudget: number;
  elapsedNs: number; peakStack: number; heapComparisons: number;
  rejected: Record<string, number>;
  constraints: {
    laps: number; lapsDone: number; maxStops: number; lapStep: number; minStint: number; topK: number;
    twoCompoundRule: boolean; weather: string; pitLossUs: number; pitLossDiscountedUs: number; discountUntilLap: number;
  };
  strategies: { rank: number; predictedUs: number; stops: number; startLap: number; stints: StrategyStint[] }[];
  baseline: { name: string; predictedUs: number; startLap: number; stints: StrategyStint[] };
  tree?: { kind: 'nary_tree'; size: number; height: number; truncated: boolean; nodes: TreeNodeJson[] };
  traversals?: Record<string, number[]>;
}
export interface TreeNodeJson {
  id: number; parent: number; depth: number; children: number; compound: Compound; startLap: number; endLap: number;
  partialUs: number; boundUs: number; outcome: string; reason: number;
}

export interface TraceStep {
  file: string; line: number; message: string; highlight: number[]; state: Record<string, unknown>;
}
export interface TraceJson { truncated: boolean; steps: TraceStep[] }
