// Cloudflare Pages Function: same-origin proxy for GitHub release assets.
// GET /release-bin/<version>/<file>
//
// The GitHub Release assets are the single source of truth for firmware
// binaries (they are no longer committed to docs/). github.com release
// download URLs send no CORS headers, so the browser flasher cannot fetch
// them directly — this function fetches them server-side and serves them
// same-origin. Content is pinned by the release tag, so responses are
// safe to cache immutably.
const REPO = "ZeroNull-Software/OSSM-Lite";
const FILES = new Set(["firmware.bin", "partitions.bin", "bootloader.bin"]);

export async function onRequestGet({ params }) {
  const { version, file } = params;
  // Strict allowlist: version tags are yyyy.mm.bbb, files are the known bins.
  if (!/^\d{4}\.\d{2}\.\d{3}$/.test(version) || !FILES.has(file)) {
    return new Response("Not found", { status: 404 });
  }
  const upstream = await fetch(
    `https://github.com/${REPO}/releases/download/${version}/${file}`,
    { redirect: "follow" }
  );
  if (!upstream.ok) {
    return new Response("Release asset not found", { status: 404 });
  }
  return new Response(upstream.body, {
    status: 200,
    headers: {
      "Content-Type": "application/octet-stream",
      "Cache-Control": "public, max-age=31536000, immutable",
    },
  });
}