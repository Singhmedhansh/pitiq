'use client';
import { useEffect } from 'react';

/** Registers /sw.js (generated at build time) so the app reloads offline. */
export function ServiceWorker() {
  useEffect(() => {
    if (process.env.NODE_ENV !== 'production' || !('serviceWorker' in navigator)) return;
    navigator.serviceWorker.register('/sw.js').catch(() => { /* offline support is optional */ });
  }, []);
  return null;
}
