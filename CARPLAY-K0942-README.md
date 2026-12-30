# Audi A8 D4 MMI 3G+ (K0942_4) — native wired Apple CarPlay (RX22 port)

Working fork/adaptation of RX22 (`johnsonliu51/audi-mmi3g-research`) for
Audi A8 D4 MMI 3G+ `HN+R_EU_AU_K0942_4`, targeting **native wired CarPlay over
USB** (no Bluetooth pairing needed).

## Status (2026-12-29)

- USB CarPlay personality (`APPLE_MODE4_REQUEST`, config 6) works.
- Lockdown Pair + iPhone Trust works; pair record persistence works.
- `StartSession` + TLS to lockdownd + `StartService com.apple.carkit.service`
  work when USB does not stall.
- **Current blocker:** random QNX `libusbdi` bulk OUT NAK/timeouts (0.5–45 s)
  during TLS/request sends; no run has reached `iap2_path=paired_carkit` yet.
- SSH access to the test MMI was lost after a power cycle (boot hook not yet
  verified; SSH card may need reinsertion).
- Full details, test matrix, pitfalls and next steps: [`HANDOFF-K0942.md`](HANDOFF-K0942.md).
- Later 2026-12-30 documentation split by kind:
  [`docs/TESTS-2026-12-30.md`](docs/TESTS-2026-12-30.md) (observed tests),
  [`docs/RESEARCH-2026-12-30-external.md`](docs/RESEARCH-2026-12-30-external.md) (external research),
  [`docs/PLAN-2026-12-30-hypotheses.md`](docs/PLAN-2026-12-30-hypotheses.md) (hypotheses and plan).

## Layout

- `r11/port/stack_test.c` — `--receiver` main flow, pair persistence, retries.
- `r11/port/native/src/lockdown.c` — Lockdown RPC, StartSession/TLS/StartService.
- `r11/port/native/src/phone.c` — USB ↔ mux TCP stream; current tree is
  single-threaded pump + randomized per-process source port.
- `r11/port/protocol/usbmux_host.c` — mux/TCP emulation, send gating, timeouts.
- `r11/port/native/src/usb_qnx.c` — QNX `libusbdi` bulk IN/OUT.
- `r11/port/r8_pair.h` — fresh pair record generation.
- `r11/build-qnx.sh` — QNX build script (see handoff for env vars).

## Not included

No MFi identity/certificates, `pair.plist`, private keys, raw logs or VIN.
Upstream `LICENSE` and SPDX headers are preserved.


## Research references (2026-12-29)

- `wdijahah/bmw-cic-mmi` — QNX 6.3.2/SH4 CarPlay on BMW CIC: `USBD_TIME_INFINITY` bulk handling, io-usb hang recovery (EHCI port cycle / io-usb restart), NCM notification/endpoint rules, pair-record EscrowBag.
- `shilapi/xcertplay` (DiPlay) — current usbmux/Lockdown/CarKit reference implementation.
- `johnsonliu51/audi-mmi3g-research` — upstream RX22 plus unmerged `research/rx35-rx36-usb` branch.
- `rivit98/audi-MMI-tools`, `eeyrnt/openmmi-3gplus`, `rtammekivi/mmi3g-endgame`, `Ervins29/mmi3gp-carplay` — MMI 3G+ video/DSP/USB/CarPlay-lineage research.

See section 9 of [`HANDOFF-K0942.md`](HANDOFF-K0942.md) for details and applied test36 changes.
