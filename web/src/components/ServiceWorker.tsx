'use client';
import { useEffect, useRef, useState } from 'react';

/**
 * Registers /sw.js (generated at build time) so the app works offline.
 * When a newer version has been installed while this tab is open, it waits
 * (this tab keeps its own files) and a small notice offers to reload.
 */
export function ServiceWorker() {
  const [waiting, setWaiting] = useState<ServiceWorker | null>(null);
  const reloadRequested = useRef(false);

  useEffect(() => {
    if (process.env.NODE_ENV !== 'production' || !('serviceWorker' in navigator)) return;
    // Reload only when the user asked for the new version. A first visit also
    // fires controllerchange (the worker claims the page) and must not reload.
    const onControllerChange = () => {
      if (reloadRequested.current) { reloadRequested.current = false; window.location.reload(); }
    };
    navigator.serviceWorker.addEventListener('controllerchange', onControllerChange);
    navigator.serviceWorker.register('/sw.js').then((registration) => {
      const offer = (worker: ServiceWorker | null) => { if (worker && navigator.serviceWorker.controller) setWaiting(worker); };
      offer(registration.waiting);
      registration.addEventListener('updatefound', () => {
        const installing = registration.installing;
        installing?.addEventListener('statechange', () => { if (installing.state === 'installed') offer(installing); });
      });
    }).catch(() => { /* offline support is optional */ });
    return () => navigator.serviceWorker.removeEventListener('controllerchange', onControllerChange);
  }, []);

  if (!waiting) return null;
  return (
    <div className="update-notice" role="status">
      <span>A new version of PitIQ is ready.</span>
      <button className="button small primary" onClick={() => { reloadRequested.current = true; waiting.postMessage('SKIP_WAITING'); }}>Reload</button>
      <button className="button small" onClick={() => setWaiting(null)}>Later</button>
    </div>
  );
}
