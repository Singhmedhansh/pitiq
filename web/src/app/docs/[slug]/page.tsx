import { notFound } from 'next/navigation';
import { DOCS } from '@/docs/docs';
import { DocsNav } from '@/docs/DocsNav';

export function generateStaticParams() {
  return DOCS.map((d) => ({ slug: d.slug }));
}
export const dynamicParams = false;

export async function generateMetadata({ params }: { params: Promise<{ slug: string }> }) {
  const { slug } = await params;
  return { title: `${DOCS.find((d) => d.slug === slug)?.title ?? 'Document'} · PitIQ` };
}

export default async function DocPage({ params }: { params: Promise<{ slug: string }> }) {
  const { slug } = await params;
  const doc = DOCS.find((d) => d.slug === slug);
  if (!doc) notFound();
  return (
    <div className="page docs-page">
      <div className="docs-layout">
        <DocsNav current={doc.slug} />
        <article className="doc-body">
          <p className="doc-source">Source: <code>{doc.path}</code></p>
          {/* Our own Markdown, converted at build time by scripts/build-docs.mjs. */}
          <div dangerouslySetInnerHTML={{ __html: doc.html }} />
        </article>
      </div>
    </div>
  );
}
