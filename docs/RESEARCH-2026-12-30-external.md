# External research notes — 2026-12-30

Scope: **facts taken from external sources** (GitHub issues/PRs/commits, papers, repositories), with references.
They are not our test results. Our observations are in [`TESTS-2026-12-30.md`](TESTS-2026-12-30.md);
hypotheses and plan are in [`PLAN-2026-12-30-hypotheses.md`](PLAN-2026-12-30-hypotheses.md).

## 1. `wdijahah/bmw-cic-mmi` — issues and code state

Checked 2026-12-30 ~07:00 CET.

- `main` latest commit: `0c9c3b1` (2026-12-21), `github: add issue forms...`.
- Issue #25 (open, 28 comments, last comment 2026-12-29):
  - underlying wired hang remains: `ncm out` / `usbmux out: no completion in 5000 ms (phone not reading)`
    every ~80 s–23 min on working BMW builds;
  - release 2026.12.16 recovery works by port power off/on (~21 s) and resumes CarPlay on CIC per user reports;
  - PR #41 (io-usb late exit) and PR #249 (io-usb second spawn path) are open/unmerged; they address recovery,
    not the hang itself;
  - users report wireless CarPlay (USB Wi-Fi adapter, e.g. RTL8821CU) avoids the USB hang because the iPhone
    is not on USB.
- Issue #52 (closed 2026-12-22) and #154 (closed 2026-12-23):
  - reports on BMW CIC: RSA-2048 pair-key generation on SH4 takes 12–90 s; at inherited priority 11 it starves
    `io-usb` (priority 10) and other CIC threads; the iPhone in config 6 drops ubmux / leaves the bus while
    waiting, before the `Pair` request is sent;
  - patch in #52: keep `root.pem` and `host.pem` in `state/lockdown/` (0600), regenerate only when missing,
    and lower priority to 8 during generation (restore after);
  - #154 has an attached `0001-keep-pairing-keys.patch` with the same caching approach;
  - raw `main` `cpl/src/wired/lockdown.c` and `iphone_wired.c` checked 2026-12-30 do **not** contain the
    key-caching code (pair_record_generate still generates both RSA keys each time).
- Issue #35 comments / #25 comment #20 (2026-12-22): an owner fixed an initial connection problem on iPhone 18 Pro
  by adding `sleep_ms(750)` between usbmux initialization and the first lockdown connection in
  `open_lockdown()` (`cpl/src/wired/iphone_wired.c`).
- Issue #167 (open, 2026-12-22): reports of wired CarPlay failing during NCM on iPhone 18 Pro Max / iOS 27.3;
  comments report another iPhone 17 / 13 works on the same car; phone-specific NCM bring-up issue suspected.
- Issue #398 (open, 2026-12-29): F10 CIC `CarPlay running` but stream 110 gets zero video frames; logs show
  only empty opcode 2 screen packets, iPhone never sends video setup; maintainer comment says connection/pairing
  and screen stream look normal, likely phone-side; suggested restarting iPhone, unlocking, forgetting car.
- New PRs/issues on 2026-12-30 (`#414`, `#415`, `#416`, `#413`, `#359`, etc.) concern installer, display,
  microphone language, split screen, etc.; no USB hang fix.
- Issue #90 (closed comments) and #271 relate to CIC video/DSP issues (e.g. DSP hardware failure), not our MMI.

## 2. Magic Box thesis (external reference for the fake-iPhone dongle)

- Source: *Reverse Engineering of "Magic Box": A Device for Screen Projection to CarPlay-Enabled Vehicles*
  (OhioLINK ETD, accession `osu1721409456103959`), sections 2.2.2, 2.2.3, 2.2.4, 4.6.2.
- Described factory CarPlay sequence: host sees iPhone `05ac:12a8` with 4 configs; sends `C0 53` (wLength 4,
  get enabled capabilities) → Magic Box answers `01 00 00 00`; then `40 51 01 00 00 00 00 00` (USB role switch);
  device disconnects and host must become USB device (CarPlay accessory); device (now host) enumerates
  accessory, sends handshake `FF 55 02 00 EE 10`, iAP2 SYN/ACK, MFi authentication, identification;
  CarPlay runs over NCM with HTTP/RTSP streams.
- Thesis states the MFi chip in Magic Box is needed for its AutoKit/CarPlay-to-iPhone role, not for emulating an
  iPhone to the car.

## 3. CPC200-CCPA / AutoKit host-only receiver dongle research

- Repositories checked:
  - `MiliAxe/linux-carplay-ccpa` (2026-12-28, MIT): C11 client for CPC200-CCPA; files `usb_ccpa.c`, `protocol.c`,
    `video_ff.c`, `audio_sdl.c`; VID `0x1314`, PID `0x1520/0x1521`; default 800x480; framing `0x55AA55AA`.
  - `lvalen91/CPC200-CCPA_resources`: protocol docs (`documentation/02_Protocol_Reference/usb_protocol.md`,
    `video_protocol.md`, `audio_protocol.md`, `host_app_guide.md`): transport interface 0 class `0xFF`,
    bulk OUT `0x02` / IN `0x83` (512 B), no AOA control; 16-byte header; init/watchdog ~10 s; heartbeat every 2 s;
    message types 1 Open, 6 VideoData (20 B + Annex-B H.264), 7 AudioData/PCM or commands, 5 Touch, 8 Command,
    0x19 BoxSettings; commands for Siri/media/knob/etc.
  - `lvalen91/ocbm`, `ycryga/open-headunit-ccpa-releases`, `Gadzhovski/mib1-high-carplay-androidauto`.
- This dongle class requires separate hardware not currently owned; the existing fake-iPhone dongle is a different
  device class (factory role-switch emulator).

## 4. Other repositories check

- `d4rpx1/MMI-3G-Plus-reloaded`: latest commit `0ae19c8` (2026-12-30 00:22 UTC), no open issues; unchanged
  during the later session.
- `lkusinski/audi-a8-d4-mmi3gp-carplay-k0942`: GitHub API search for K0942 CarPlay repos returned only this
  repository; no other public K0942 CarPlay port found.
- `rtammekivi/mmi3g-endgame`: commits on 2026-12-30 are refactoring/headers; README still lists MMI 3G+ as
  not supported (`❌`).
- `rivit98/audi-MMI-tools`: commits on 2026-12-29 are Android Auto/UI/docs; no CarPlay implementation.
- `johnsonliu51/audi-mmi3g-research`: latest commit `2171009` (2026-12-21); no new commits.
- `f-io/LIVI`: 2026-12-30 commits add subtitles/audio-track support and GStreamer bundle updates; not related
  to our MMI host-only integration.
- `valinet/nbt-aacp`: 2026-12-29 commits are documentation/call/wireless tests; no new QNX EHCI fix relevant
  to MMI.
