# tallighty-flasher (Cloudflare Worker)

Static ESP Web Tools flasher for **tallighty.rioli.app**, deployed as a Worker with [static assets](https://developers.cloudflare.com/workers/static-assets/).

## Deploy via Workers Builds (recommended)

Connect this Git repository in the Cloudflare dashboard (**Workers & Pages** → **tallighty-flasher** → **Settings** → **Build**). Workers Builds clones the repo and runs your build/deploy commands; it does **not** use GitHub Actions or local `wrangler` credentials on your machine.

| Setting | Value |
|--------|--------|
| **Root directory** | `web-flasher` |
| **Build command** | `npm run build` |
| **Deploy command** | `npx wrangler deploy` (default) |
| **Production branch** | `main` (or your default branch) |

**Build watch paths** (optional but recommended): include `web-flasher/**` and `firmware/**` so pushes that only touch firmware still rebuild Install binaries.

`npm run build` runs `scripts/cf-build.sh`, which:

1. Installs PlatformIO via pip (Python 3.12 from `.python-version`)
2. Builds the ESP32-C3 SuperMini env under `../firmware`
3. Copies artifacts into `web-flasher/bins/` via `firmware/scripts/prepare_web_flasher.py`
4. Stages `index.html`, `manifest.json`, and bins into `.deploy/` (gitignored; created on the builder)

The first PlatformIO build on Cloudflare can take several minutes (toolchain download). Enable **build caching** in the dashboard if available.

**HTML-only build (no firmware):** set build variable `SKIP_FIRMWARE_BUILD=1`. Staging will fail unless `web-flasher/bins/*.bin` are already present in the clone (they are normally gitignored, so this is only for debugging).

## Deploy from your machine (optional)

After building bins locally:

```bash
cd firmware
pio run -c platformio.c3-mini.ini -e c3-mini
pio run -c platformio.c3-mini.ini -e c3-mini -t buildfs
python3 scripts/prepare_web_flasher.py

cd ../web-flasher
npm run deploy
```

This stages bins into `.deploy/` and runs `wrangler deploy` with your Cloudflare login.