import type { Compound as CompoundName } from '@/engine/types';
import { COMPOUND_FROM_INDEX } from '@/race/format';

const LETTER = { soft: 'S', medium: 'M', hard: 'H' } as const;

export function CompoundBadge({ compound, title }: { compound: CompoundName | number; title?: string }) {
  const name = typeof compound === 'number' ? COMPOUND_FROM_INDEX[compound] : compound;
  return <span className={`compound ${name}`} title={title ?? `${name} tyre`} aria-label={`${name} tyre`}>{LETTER[name]}</span>;
}
