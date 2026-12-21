# Tallighty web config (Cloudflare)

Static site that follows the captive portal (`firmware/data/index.html`): same glass layout, stepwise first setup, then the control page. Settings stay in the browser. **Not** a firmware flasher — no ESP Web Tools, USB, or device network calls.

## First setup

1. Choose **New setup** or **Restore backup**. True first setup has no Back. **Set up again** has Back.
2. **Restore backup**: choose a `.json` backup, then the login password twice, then Confirm. Nothing is saved until Confirm.
3. **New setup**: Wi-Fi name and password, with Nearby and Reload, then the Tally Arbiter computer address, then the hotspot name, then the login password twice, then Confirm.
4. Confirm shows the actual passwords and saves. There is no Ready page.
5. After setup, the control page opens.

Setup JSON is `tallighty-setup` version 1. It carries `wifi.ssid`, `wifi.pass`, `server.ip`, and the four saved brightness presets. Each preset stores its level (20, 40, 60, 80) and the Operator/Talent text and background mix that Save writes. The JSON does not store the current brightness status: not the selected preset, and not the live mix. Hotspot name and login password are not written into that JSON. Restore applies the four presets on Confirm and leaves the current brightness status as it is.

## Control page

Camera, hide number, Left / Right / Flip / Reset, and brightness. Brightness has the same 4 presets as the device and portal: 20%, 40%, 60%, 80%.

- First press recalls that preset.
- Second press on the same button shows **Save?** / **儲存？** and does not save yet.
- Third press saves the current Operator and Talent text and background mix into that preset.
- Pressing a different preset recalls that other preset and cancels a pending Save?.

The tall Operator and Talent brightness capsules stay on this page.

## Local preview

```bash
cd web-config
npm install
npm run dev
```

Open the URL Wrangler prints (usually `http://localhost:8787`). A plain static server on `web-config/public` also works.

## Sync theme from captive portal

After changing portal styles:

```bash
./scripts/sync-web-config-theme
# or from this directory:
npm run sync-theme
```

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

- `public/index.html` — portal shell with stepwise first setup and the control page
- `public/theme.css` — copied from captive portal (run sync script after portal CSS changes)
- `public/app.css` — kept for existing deploy paths
- `public/app.js` — stepwise setup, local save, and the 4-preset control page
