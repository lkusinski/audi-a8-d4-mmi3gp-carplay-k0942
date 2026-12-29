# Audi A8 D4 MMI 3G+ (K0942_4) — wired Apple CarPlay research (RX22 port)

This is a working fork / adapted copy of RX22 (`johnsonliu51/audi-mmi3g-research`)
for Audi A8 D4 MMI 3G+ `HN+R_EU_AU_K0942_4`, focused on native wired CarPlay
over the iPhone USB mux interface.

Current status, discoveries, blockers and next steps are in
[`HANDOFF-K0942.md`](HANDOFF-K0942.md).

Notes:
- No MFi identity/certificates, device pair records, private keys or raw logs
  are included in this repository.
- Upstream license and headers are preserved (`LICENSE`, SPDX headers).
- Build QNX target binaries with `r11/build-qnx.sh` (see handoff for env vars).
