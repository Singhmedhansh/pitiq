/** Static export: the whole app is HTML, JS, CSS and pitiq.wasm. No server code. */
const nextConfig = {
  output: 'export',
  trailingSlash: true,
  images: { unoptimized: true },
  reactStrictMode: true,
};
export default nextConfig;
