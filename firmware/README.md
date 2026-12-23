# Firmware

Each board version has its own PlatformIO project:

| Version | Project | Matches |
|---------|---------|---------|
| **L** | [`L/`](L/) | Original board in [`../hardware/L`](../hardware/L) |
| **S** | [`S/`](S/) | Smaller board in [`../hardware/S`](../hardware/S). Copied from L so pins, display, and the portal can change independently. |

Build from the matching folder:

```bash
cd firmware/L   # or firmware/S
pio run -e c3-mini
```
