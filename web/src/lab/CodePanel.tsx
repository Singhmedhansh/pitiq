'use client';
import { useEffect, useMemo, useRef } from 'react';

export interface SourceBundle {
  files: Record<string, { path: string; sha256: string; text: string }>;
  regions: Record<string, { file: string; start: number; end: number }>;
}

const KEYWORDS = /\b(if|else|for|while|do|return|switch|case|default|break|continue|static|const|struct|typedef|enum|sizeof|void|NULL|true|false)\b/;
const TYPES = /\b(int32_t|int64_t|uint32_t|uint64_t|bool|char|size_t|int|[A-Z][A-Za-z]+)\b/;

function highlight(line: string) {
  const parts: React.ReactNode[] = [];
  let rest = line;
  let key = 0;
  const comment = rest.search(/\/\*|\/\//);
  let tail = '';
  if (comment >= 0) {
    tail = rest.slice(comment);
    rest = rest.slice(0, comment);
  }
  const tokens = rest.split(/(\s+|[(){}\[\];,.*&<>=!+\-/%?:])/);
  for (const token of tokens) {
    if (!token) continue;
    if (/^".*"$/.test(token)) parts.push(<span key={key++} className="c-string">{token}</span>);
    else if (/^\d/.test(token)) parts.push(<span key={key++} className="c-number">{token}</span>);
    else if (KEYWORDS.test(token) && token.match(KEYWORDS)?.[0] === token) parts.push(<span key={key++} className="c-keyword">{token}</span>);
    else if (TYPES.test(token) && token.match(TYPES)?.[0] === token && token.length > 2) parts.push(<span key={key++} className="c-type">{token}</span>);
    else parts.push(token);
  }
  if (tail) parts.push(<span key={key++} className="c-comment">{tail}</span>);
  return parts;
}

/** Shows real engine source with one line highlighted (the line a trace step reports). */
export function CodePanel({ sources, region, file, line, verified }: {
  sources: SourceBundle; region?: string; file?: string; line?: number; verified: boolean | null;
}) {
  const view = useMemo(() => {
    // Prefer the region containing the active line, then the requested region.
    if (file && line) {
      const containing = Object.entries(sources.regions).find(([, r]) => r.file === file && line >= r.start - 1 && line <= r.end + 1);
      if (containing) return { name: containing[0], ...containing[1] };
      return { name: `${file} around line ${line}`, file, start: Math.max(1, line - 10), end: line + 10 };
    }
    if (region && sources.regions[region]) return { name: region, ...sources.regions[region] };
    return null;
  }, [sources, region, file, line]);
  const activeRef = useRef<HTMLLIElement | null>(null);
  useEffect(() => { activeRef.current?.scrollIntoView({ block: 'nearest' }); }, [line, view]);
  if (!view) return <p className="note">No source region selected.</p>;
  const text = sources.files[view.file]?.text.split('\n') ?? [];
  const lines = text.slice(view.start - 1, view.end);
  return (
    <div className="code-panel">
      <div className="code-head">
        <span className="code-file">{sources.files[view.file]?.path ?? view.file}</span>
        <span className="note">lines {view.start}–{view.end}</span>
        <span className={`tag ${verified ? 'live' : ''}`} title="SHA-256 of this file compared with the hash compiled into pitiq.wasm">
          {verified == null ? 'Checking source…' : verified ? 'Matches compiled engine' : 'Source differs from the engine'}
        </span>
      </div>
      <div className="code" tabIndex={0} role="region" aria-label={`Source code, ${view.name}`}>
        <ol aria-label={`C source of ${view.name}`}>
          {lines.map((text, index) => {
            const number = view.start + index;
            const active = number === line && view.file === file;
            return (
              <li key={number} className={active ? 'active' : ''} ref={active ? activeRef : undefined} aria-current={active ? 'step' : undefined}>
                <span className="ln">{number}</span><code>{highlight(text)}</code>
              </li>
            );
          })}
        </ol>
      </div>
    </div>
  );
}

/** Compares the SHA-256 of each displayed file with the hash compiled into the WASM module. */
export async function verifySources(sources: SourceBundle, engineHashes: Record<string, string>): Promise<boolean> {
  const encoder = new TextEncoder();
  for (const [name, file] of Object.entries(sources.files)) {
    const digest = await crypto.subtle.digest('SHA-256', encoder.encode(file.text));
    const hex = Array.from(new Uint8Array(digest)).map((b) => b.toString(16).padStart(2, '0')).join('');
    if (engineHashes[name] && engineHashes[name] !== hex) return false;
    if (!engineHashes[name]) return false;
  }
  return true;
}
