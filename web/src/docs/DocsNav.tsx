import Link from 'next/link';
import { DOCS, GROUPS } from './docs';

export function DocsNav({ current }: { current?: string }) {
  return (
    <nav className="panel docs-nav" aria-label="Documents">
      {GROUPS.map(([group, label]) => (
        <div key={group}>
          <h2 className="unit">{label}</h2>
          <ul>
            {DOCS.filter((d) => d.group === group).map((d) => (
              <li key={d.slug}><Link href={`/docs/${d.slug}/`} aria-current={d.slug === current ? 'page' : undefined}>{d.title}</Link></li>
            ))}
          </ul>
        </div>
      ))}
    </nav>
  );
}
