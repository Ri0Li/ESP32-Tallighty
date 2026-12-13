# Tallighty web config (Cloudflare)

Static site that **simulates the captive portal** (`firmware/data/index.html`): same glass layout and setting groups, backed by `tallighty-config` JSON in the browser. **Not** a firmware flasher — no ESP Web Tools, USB, or device network calls.

## Primary flow

1. **Import** `tallighty-config.json`. Pull it from the device with `./scripts/export-device-config.sh` (or portal **Config → Export**), or pick **New config**.
2. **Edit** Wi‑Fi, hotspot, server, display (camera, brightness pills, rotation/flip), and fill light (lit faces, brightness, colour or effect, FX speed). Export/import JSON round-trips `fill.brightness`, `fill.faces`, `fill.mode`, `fill.colour`, `fill.rgb`, `fill.fx`, and `fill.fxSpeed`. Colour mode still keeps effect, speed, and RGB in the file. Hold **SET** on the device to switch Fill light and Tally — this site has no mode switch.
3. **Export JSON** as `tallighty-config.json`.

Applying settings on hardware: captive portal **Config → Upload**, or `./scripts/flash-with-config.sh` with the exported file.

## Also available

| Feature | Notes |
|--------|--------|
| **Summary** | Collapsible checklist of current values |
| **Advanced: raw JSON** | Secondary; **Apply to forms** re-imports into the simulator |
| **EN / 繁體中文** | Matches portal strings where practical |
| **Theme** | Synced CSS via `theme.css` |

## Sync theme from captive portal

After changing portal styles:

```bash
./scripts/sync-web-config-theme
# or from this directory:
npm run sync-theme
```

## Local preview

```bash
cd web-config
npm install
npm run dev
```

Open the URL Wrangler prints (usually `http://localhost:8787`).

## Deploy to Cloudflare

1. [Install Wrangler](https://developers.cloudflare.com/workers/wrangler/install-and-update/) and log in: `npx wrangler login`
2. Deploy (either path deploys the same Worker `tallighty-config`):

**From repo root** (matches Cloudflare Workers Builds):

```bash
npm install
npx wrangler deploy
# or: npm run deploy
```

**From `web-config/`** (local dev workflow):

```bash
npm install
npm run deploy
```

### Cloudflare Workers Builds

| Setting | Value |
|--------|--------|
| **Root directory** | `/` (repository root; default) |
| **Build command** | `npm install` (optional; installs root `wrangler`) |
| **Deploy command** | `npx wrangler deploy` or `npm run deploy` |

Do **not** point Builds root at `web-config` unless you change the deploy command to run there without the repo-root `wrangler.jsonc` — the root config uses `assets.directory = "./web-config/public"`.

3. In the Cloudflare dashboard, attach a **custom domain** or use the `*.workers.dev` hostname Wrangler reports.

Change the Worker name in both `wrangler.jsonc` files (`name`, repo root and `web-config/`) if you need a different subdomain.

## Files

- `public/index.html` — portal simulator shell
- `public/theme.css` — copied from captive portal (run sync script after portal CSS changes)
- `public/app.css` — site extras
- `public/app.js` — import/export, form ↔ JSON sync