// Converts the project's Markdown documents to HTML at build time (marked),
// for the Documentation page. Output: src/docs/generated/docs.json.
// Links between the documents are rewritten to the site's /docs/<slug>/ pages.
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { marked } from 'marked';

const root = new URL('../../', import.meta.url);
const DOCS = [
  ['guides', 'report', 'docs/ACADEMIC_REPORT.md', 'Academic report'],
  ['guides', 'readme', 'README.md', 'Read me'],
  ['guides', 'demo', 'docs/FACULTY_DEMO_GUIDE.md', 'Faculty demo guide'],
  ['guides', 'viva', 'docs/VIVA_GUIDE.md', 'Viva guide'],
  ['guides', 'build', 'docs/BUILD.md', 'Building PitIQ'],
  ['guides', 'benchmarks', 'docs/BENCHMARK_GUIDE.md', 'Benchmark guide'],
  ['guides', 'troubleshooting', 'docs/TROUBLESHOOTING.md', 'Troubleshooting'],
  ['design', 'syllabus', 'DSA_SYLLABUS_MAPPING.md', 'Syllabus mapping'],
  ['design', 'architecture', 'ARCHITECTURE.md', 'Architecture'],
  ['design', 'simulation', 'SIMULATION_MODEL.md', 'Simulation model'],
  ['design', 'testing', 'TESTING_PLAN.md', 'Testing plan'],
  ['design', 'prd', 'PRD.md', 'Product requirements'],
  ['design', 'design-system', 'DESIGN_SYSTEM.md', 'Design system'],
  ['design', 'status', 'DEVELOPMENT_STATUS.md', 'Development log'],
];
const slugOf = new Map(DOCS.map(([, slug, path]) => [path.split('/').pop(), slug]));

const renderer = new marked.Renderer();
const baseLink = renderer.link.bind(renderer);
renderer.link = function (token) {
  const file = token.href.split('#')[0].split('/').pop();
  if (slugOf.has(file)) token = { ...token, href: `/docs/${slugOf.get(file)}/${token.href.includes('#') ? '#' + token.href.split('#')[1] : ''}` };
  return baseLink(token);
};
// Wide tables scroll inside their own box instead of widening the page.
const baseTable = renderer.table.bind(renderer);
renderer.table = (token) => `<div class="table-wrap">${baseTable(token)}</div>`;

const out = DOCS.map(([group, slug, path, title]) => {
  const markdown = readFileSync(new URL(path, root), 'utf8');
  return { group, slug, path, title, html: marked.parse(markdown, { renderer, gfm: true }) };
});
mkdirSync(new URL('../src/docs/generated/', import.meta.url), { recursive: true });
writeFileSync(new URL('../src/docs/generated/docs.json', import.meta.url), JSON.stringify(out));
console.log(`build-docs: ${out.length} documents`);
