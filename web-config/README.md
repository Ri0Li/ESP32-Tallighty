# Tallighty web config

Static desktop page for making a Tallighty config JSON. The page does not log in, talk to a light, or flash firmware.

The captive portal on the light stays stepwise. This site does not copy that Next flow, the opening setup page, or the portal login.

## One page

The page shows:

- Wi-Fi name and password
- Tally Arbiter computer address
- Brightness with the same 4 presets as the device: 20%, 40%, 60%, 80%
- Import and export of the config JSON
- Reset, which clears the form

Export writes `tallighty-config.json`. That file carries only `wifi.ssid`, `wifi.pass`, `server.ip`, and `display.presets`. It does not carry a login password, hotspot name, or live display status. After that file is loaded on a light, the portal still asks for the login password and the rest of setup.

Import accepts that same `tallighty-config` version 1 file.

Reloading this page starts with an empty form. The page does not keep the previous Wi-Fi, server, or preset values.

Brightness presets:

- First press recalls that preset.
- Second press on the same button shows **Save?** / **儲存？** and does not save yet.
- Third press saves the current Operator and Talent text and background mix into that preset.
- Pressing a different preset recalls that other preset and cancels a pending Save?.

The tall Operator and Talent brightness capsules stay on this page.

## Local preview

```bash
npm install
npm run dev
```

Run those commands from the repo root. Open the URL it prints (usually `http://localhost:8787`). A plain static server on `web-config/public` also works.

## Sync theme from captive portal

After changing portal styles:

```bash
./scripts/sync-web-config-theme      # L portal (default)
./scripts/sync-web-config-theme S    # S portal
# or from web-config/:
npm install
npm run sync-theme
```

Desktop width and the one-page layout live in `public/app.css`, so a theme sync does not put the phone-sized portal card back.

## Files

- `public/index.html` — one desktop settings page
- `public/theme.css` — copied from captive portal (run sync script after portal CSS changes)
- `public/app.css` — desktop layout and site extras
- `public/app.js` — one-page config JSON editor and the 4-preset brightness controls
