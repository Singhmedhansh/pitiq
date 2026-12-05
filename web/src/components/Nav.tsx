'use client';
import Link from 'next/link';
import { usePathname } from 'next/navigation';

export const PAGES = [
  { href: '/', label: 'Overview' },
  { href: '/race/', label: 'Race Control' },
  { href: '/strategy/', label: 'Strategy Lab' },
  { href: '/lab/', label: 'DSA Laboratory' },
  { href: '/performance/', label: 'Performance' },
  { href: '/circuits/', label: 'Circuit Explorer' },
  { href: '/docs/', label: 'Documentation' },
];

export function Nav() {
  const path = usePathname() || '/';
  const normalised = path.endsWith('/') ? path : `${path}/`;
  return (
    <nav className="site-nav" aria-label="Main">
      <Link href="/" className="wordmark" aria-label="PitIQ home">Pit<span>IQ</span></Link>
      <ul>
        {PAGES.map((page) => (
          <li key={page.href}>
            <Link className="nav-link" href={page.href} aria-current={normalised === page.href ? 'page' : undefined}>
              {page.label}
            </Link>
          </li>
        ))}
      </ul>
    </nav>
  );
}
