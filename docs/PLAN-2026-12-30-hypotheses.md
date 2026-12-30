# Hypotheses and plan — 2026-12-30

Scope: **unverified hypotheses and planned work**. Observed facts are in
[`TESTS-2026-12-30.md`](TESTS-2026-12-30.md); external references are in
[`RESEARCH-2026-12-30-external.md`](RESEARCH-2026-12-30-external.md).

## Constraints / decisions

- No purchases (hardware already owned only).
- CCPA receiver dongle path is not pursued (requires buying a CPC200-CCPA-class dongle).
- The existing fake-iPhone dongle cannot act as an iPhone replacement for MMI host-only mode:
  MMI has only USB host (EHCI), no USB device/OTG controller.
- Primary target remains native wired CarPlay on Audi A8 D4 MMI 3G+ K0942_4 with existing iPhone + RX22/AMI stacks.

## Hypotheses (to test, not yet proven)

- **H1 — Pairing failures on AMI are aggravated by keygen/pair-record handling.**
  Observed AMI logs show 42 s RSA keygen, then usbmux/TLS timeout, and in another run a phone-side mux reset
  (`th_seq 1281 expected 948`) with `could not make a pair record`. Hypothesis: caching root/host RSA keys,
  generating them at lower priority, and keeping pair-record format consistent between RX22 and AMI will make
  pairing quick and repeatable, avoiding the phone dropping usbmux while waiting.
- **H2 — First AMI session after config switch 6 starts on a dirty EHCI state.**
  Observed: first session after config 6 hangs at the first usbmux OUT; after recovery full EHCI reset + port
  off/on, the next session gets through usbmux and pairing/TLS. Hypothesis: doing a clean EHCI reset / port-cycle
  or fast retry at session start will increase first-session success.
- **H3 — The 750 ms delay before first lockdown helps our MMI/first connection too.**
  External reports (bmw-cic-mmi #35/#25) show benefit on iPhone 18 / iOS 27; our logs show immediate QueryType
  after config 6. Hypothesis: it is safe and may reduce initial usbmux timeouts on MMI.
- **H4 — RX22 post-RTSP-SETUP NCM OUT stall is the same link/EHCI issue.**
  Observed RX22 test50 reached `rtsp_step=setup status=200` then the first NCM OUT (389 B) timed out 10 times.
  Hypothesis: retrying/recovering the link or adjusting transfer behavior can get past this without changing the
  AirPlay protocol flow. (Blind `usbd_reset_pipe` was already reverted once; avoid repeating without diagnosis.)
- **H5 — Phone/iOS variation may matter.**
  External issue #167 reports NCM failure on iPhone 18 Pro Max / iOS 27.3 while other iPhones work. If another
  physical iPhone is available at no cost, testing it could separate phone-specific behavior from our stack.

## Planned work (ordered)

1. **Pairing/keygen patch (H1 + H3):**
   - add RSA key cache (`root.pem`, `host.pem`, 0600) and priority 8 during generation (adapt patch from
     bmw-cic-mmi issue #52/#154);
   - add `sleep_ms(750)` before first lockdown connection in `open_lockdown()` (AMI) / equivalent RX22 path;
   - unify or reuse pair record/state between RX22 and AMI; investigate `RootCertificate does not parse`;
   - if useful, pre-generate keys on PC/lewy and copy to MMI (never commit them).
2. **EHCI/session start (H2):**
   - add clean EHCI full reset/port-cycle or fast-retry path after config 6 / on first usbmux timeout;
   - test repeated sessions on MMI and log exact success/failure points.
3. **RX22 NCM OUT after SETUP (H4):**
   - inspect code path for 389 B NCM OUT after `rtsp_step=setup status=200`;
   - test retry/recovery/pacing options; keep changes evidence-based and commit each RX22 change.
4. **Build and deploy:**
   - build SH4 binaries with `/tmp/opencode/qnx632` toolchain;
   - when MMI SSH is restored (SD SSH card if needed), run controlled tests and record observed results in
     `TESTS-2026-12-30.md` (or a new dated tests file).
5. **Optional no-cost test (H5):** try another available iPhone/iOS if physically available.
6. **Deferred:** K0942 port of colleague installer checksums/hook; launch via RAM/SD path for now.
