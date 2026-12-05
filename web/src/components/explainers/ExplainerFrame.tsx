'use client';
import type { ReactNode } from 'react';
import type { useTrace } from './useTrace';

/** Shared chrome: title, the picture, the C line being executed, and step controls. */
export function ExplainerFrame({ id, title, intro, player, children }: {
  id: string; title: string; intro: ReactNode; player: ReturnType<typeof useTrace>; children: ReactNode;
}) {
  const { ref, step, count, playing, current, go, toggle } = player;
  return (
    <section className="explainer" aria-labelledby={id} ref={ref as React.RefObject<HTMLElement>}>
      <div className="explainer-text">
        <h2 id={id}>{title}</h2>
        {intro}
      </div>
      <div className="explainer-stage">
        {children}
        <div className="explainer-caption" aria-live="polite">
          <p className="explainer-message">{current?.message ?? 'Loading the trace from the engine…'}</p>
          {current && <p className="explainer-line"><code>{current.file}</code> line {current.line}</p>}
        </div>
        <div className="step-controls" role="group" aria-label={`Step through: ${title}`}>
          <button className="button icon small" onClick={() => go(0)} aria-label="First step">|◀</button>
          <button className="button icon small" onClick={() => go(step - 1)} aria-label="Previous step">◀</button>
          <button className="button small primary" onClick={toggle} disabled={!count}>{playing ? 'Pause' : 'Play'}</button>
          <button className="button icon small" onClick={() => go(step + 1)} aria-label="Next step">▶</button>
          <span className="explainer-count">{count ? `${step + 1} / ${count}` : ''}</span>
        </div>
      </div>
    </section>
  );
}
