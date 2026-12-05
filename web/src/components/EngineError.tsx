export function EngineError({ message }: { message: string | null }) {
  return (
    <div className="error-box" role="alert">
      <h2>The engine didn&apos;t load</h2>
      <p>{message ?? 'Unknown error.'}</p>
      <p>Reload the page. If it fails again, this browser may block WebAssembly or web workers. The native CLI (see Documentation) runs the same engine without a browser.</p>
    </div>
  );
}
