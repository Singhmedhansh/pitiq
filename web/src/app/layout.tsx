import type { Metadata } from 'next';
import '@fontsource-variable/archivo/wdth.css';
import '@fontsource/jetbrains-mono/400.css';
import '@fontsource/jetbrains-mono/500.css';
import '@/styles/globals.css';
import { Nav } from '@/components/Nav';
import { RaceProvider } from '@/race/RaceProvider';
import { ServiceWorker } from '@/components/ServiceWorker';

export const metadata: Metadata = {
  title: 'PitIQ — Formula 1 race strategy simulator',
  description: 'A Formula 1 race strategy simulator built on hand-written data structures and algorithms in C17, compiled to WebAssembly.',
};

export default function RootLayout({ children }: { children: React.ReactNode }) {
  return (
    <html lang="en-GB">
      <body>
        <a className="sr-only" href="#main">Skip to content</a>
        <RaceProvider>
          <Nav />
          <main id="main">{children}</main>
        </RaceProvider>
        <ServiceWorker />
      </body>
    </html>
  );
}
