# Tallighty web config (Cloudflare)

Static site that matches the **captive portal** look (`firmware/data/index.html`). It is **not** a firmware flasher — no ESP Web Tools, no USB, no `.bin` files.

Use it to **view, validate, lightly edit, download, and stash** `tallighty-config-XXXXXX.json` files exported from a device (**Config → Export** in the setup portal).

## What it does

| Action | Behavior |
|--------|----------|
| **Load JSON** | Validates `format: "tallighty-config"` and `version: 1` |
| **Summary** | Wi‑Fi SSID, server IP, camera, display flags; passwords masked unless you toggle **Show passwords** |
| **Download** | Re-exports as `tallighty-config-{apSuffix}.json` when `apSuffix` is present |
| **Save in browser** | Stores copies in `localStorage` on your device only (never sent to the server) |
| **Edit JSON** | Raw textarea for small tweaks, then **Apply edits** |

Applying settings to hardware is still done on the device: captive portal **Config → Upload** (`POST /config/import`).

### Optional: provision via LittleFS

Firmware can apply `/import-config.json` once at boot if you copy an export into `firmware/data/import-config.json` before `uploadfs`. That path is independent of this website.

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

- `public/index.html` — shell UI (portal layout)
- `public/theme.css` — copied from captive portal (run sync script after portal CSS changes)
- `public/app.css` — config-site extras
- `public/app.js` — validation, summary, download, localStorage