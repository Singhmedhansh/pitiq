import Link from 'next/link';
import { DOCS, GROUPS } from '@/docs/docs';
import { DocsNav } from '@/docs/DocsNav';

export const metadata = { title: 'Documentation · PitIQ' };

const SUMMARY: Record<string, string> = {
  report: 'The project report: objectives, design, every structure and why, testing, results, limitations.',
  readme: 'What is in the repository and how to start.',
  demo: 'A ten-minute walkthrough for examiners, page by page.',
  viva: 'Likely questions with short answers and where to point in the code.',
  build: 'Native, WebAssembly and web builds; tests; deployment.',
  benchmarks: 'The six comparisons, the method, and how to read the results.',
  troubleshooting: 'What to do when something does not work.',
  syllabus: 'Every syllabus topic and the module that implements it.',
  architecture: 'Engine layout, memory ownership, the WebAssembly boundary.',
  simulation: 'The race model in integers: lap times, tyres, overtakes, pit stops.',
  testing: 'What is tested, how, and the acceptance criteria.',
  prd: 'Requirements the project was built against.',
  'design-system': 'Colour, type, layout and motion rules for the interface.',
  status: 'Decisions, defects found and fixed, and progress by phase.',
};

export default function DocsIndex() {
  return (
    <div className="page docs-page">
      <div className="docs-layout">
        <DocsNav />
        <article className="docs-index">
          <h1>Documentation</h1>
          <p className="lede">Everything about how PitIQ works and how to build, run, test and present it. These pages are generated from the Markdown files in the repository, so they match what is submitted.</p>
          {GROUPS.map(([group, label]) => (
            <section key={group} aria-labelledby={`g-${group}`}>
              <h2 id={`g-${group}`}>{label}</h2>
              <ul className="doc-list">
                {DOCS.filter((d) => d.group === group).map((d) => (
                  <li key={d.slug}><Link href={`/docs/${d.slug}/`}>{d.title}</Link><span>{SUMMARY[d.slug]}</span><code>{d.path}</code></li>
                ))}
              </ul>
            </section>
          ))}
        </article>
      </div>
    </div>
  );
}
