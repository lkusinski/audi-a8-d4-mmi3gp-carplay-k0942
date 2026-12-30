# Audi A8 D4 MMI 3G+ (K0942_4) — native wired Apple CarPlay handoff

**Date:** 2026-12-30 01:13 CET (update after 2026-12-29/30 tests; previous final 2026-12-29 21:38 CET)
**Goal:** native **wired** Apple CarPlay on Audi A8 D4 MMI 3G+ `HN+R_EU_AU_K0942_4`, over USB only (no Bluetooth pairing required), without touching the existing working Android Auto setup.
**Code:** RX22 (`johnsonliu51/audi-mmi3g-research`) adapted for K0942_4 in `/home/dev/OBD2/.mmi_backup/carplay-dev/RX22-clean/`.
**GitHub:** `https://github.com/lkusinski/audi-a8-d4-mmi3gp-carplay-k0942`

**Later 2026-12-30 documentation (kept separate by kind):**
- Observed test results/facts: [`docs/TESTS-2026-12-30.md`](docs/TESTS-2026-12-30.md)
- External GitHub/paper research (not our tests): [`docs/RESEARCH-2026-12-30-external.md`](docs/RESEARCH-2026-12-30-external.md)
- Hypotheses and plan (not test results): [`docs/PLAN-2026-12-30-hypotheses.md`](docs/PLAN-2026-12-30-hypotheses.md)

---

## 2026-12-30 01:13 CET — update (latest)

- **Reached:** `stage=iap2_authenticated` (`AA05+1D02`), AirPlay `POST /pair-setup` + `pair-verify`, `stage=initial_setup event_port=49154 timing_port=49153`, `rtsp_step=setup status=200` (7 RTSP exchanges, test50 attempt5). No video frame yet.
- **Commits (this repo, up to `156fe82`):** RX mux thread + retryable bulk OUT with RX/ACK pump; NCM RX thread; NCM TX writer thread (drop stalled frame); NTB16 align 28; RTSP UTF-8 headers; EHCI full reset during port-cycle + hang marker; blind `usbd_reset_pipe` tested & reverted.
- **Root cause research:** `wdijahah/bmw-cic-mmi` issue #25 + `milestone` branch: QNX EHCI bulk OUT `no completion in 5000 ms` = ST_NO_HANDSHAKE / ST_NOT_LOADED; `usbd_reset_pipe` only for diagnosed ST_NO_HANDSHAKE; otherwise port power-cycle + EHCI reset (and io-usb restart fallback). Known hangs even on working BMW builds (every ~80 s–23 min).
- **Colleague stack:** built `d4rpx1/MMI-3G-Plus-reloaded` (`mmi-wired` + `cp-view`) with SH4 toolchain and ran on MMI: display layer 90 OK (800x480), receiver paired iPhone (iOS 27.0.1), same USB link hang before full session. Patched receiver reconnect loop + real RX22 EHCI recovery; recovery cycles work but session dies at lockdown/StartSession. See local `.mmi_backup/carplay-dev/results-2026-12-30/` (logs, patched sources, binaries, README; not committed).
- **MMI state:** test processes stopped; stock `vdev-medialaunch` / `io-fs-media -d ipod` still stopped from tests — reboot MMI to restore stock UI and clear layer 90.

## 1. Platform / hardware

- Audi A8 D4 2011, 4.2 TDI, MMI 3G+ 5F.
- Software: `HN+R_EU_AU_K0942_4` (`4H0 035 654`), HW `4H0 035 670 C`, MainUnit 1034, hwSample D1.
- QNX 6.3.2 `HB_SH7785 shle`, SH4, 800×480; DM642 video output up to 720×576; Wi-Fi 88W8688 is 2.4 GHz only.
- iPhone USB: `05ac:12a8`; CarPlay personality after vendor request `0x52 index 4` (`APPLE_MODE4_REQUEST`), config 6:
  - mux interface `ff/fe/02`
  - NCM `control=3, data=4, alt=1, IN=0x88, OUT=0x06, notify=0x87, apple_ethernet=1`
- MMI SSH is reached through the Khadas hotspot/proxy path (see section 8).

## 2. Test infrastructure

- Khadas VIM2 `100.118.125.123`, root key `~/.ssh/id_ed25519_codebuff`.
  - Powered from a **powerbank** (survives car power-off).
  - `wlx40a5ef1090ac` connects to MMI hotspot `Audi07829` (`192.168.1.201/24`).
  - `mmi-wifi.service`, `mmi-ssh-proxy.service` (`100.118.125.123:22222 -> 192.168.1.1:2222`).
  - **After every Khadas reboot** run:
    `ip rule add pref 100 from 192.168.1.201 lookup 100`
- MMI SSH: `ssh mmi` from CT310 through the proxy, key `~/.ssh/mmi_ed25519`.
- **Important:** MMI must be powered (ignition/accessory or separate MMI power) for USB/hotspot; the engine is not required, but a weak battery warning means stop tests / use a sufficiently strong charger or start the engine safely. Tests were paused on 2026-12-29 at 21:31 because of the `battery weak, start the engine` warning.
- On the MMI, `vdev-medialaunch` and stock iPod owners are stopped during tests. Restore/reboot MMI afterwards.
- `layermanagerV2` PID used as the last receiver arg: `106529` (verify with `pidin` after MMI restart).

## 3. Repository layout and build

Important source files in `RX22-clean/`:

- `r11/port/stack_test.c` — `--receiver` main flow; currently includes pair-record persistence and retry wrapper around `cp_carkit_open`.
- `r11/port/native/src/lockdown.c` — Lockdown RPC: `GetValue`, `Pair`, `StartSession`, `StartService`, TLS transition.
- `r11/port/native/src/phone.c` — USB ↔ mux TCP stream transport; currently single-threaded `pump()` (RX thread variant was tested and kept only as `.test32-rxthread`), randomized per-process source port start, debug timing prints.
- `r11/port/protocol/usbmux_host.c` — TCP/mux-over-USB emulation, send gating, timeouts; `write_timeout_ms=2000`, `acknowledgement_timeout_ms=15000`.
- `r11/port/native/src/usb_qnx.c` — QNX `libusbdi`; `BUFFER_SIZE 8192`, allows write timeout up to 45000 (currently callers use 2 s).
- `r11/port/native/src/tls_openssl.c` — TLS via MMI OpenSSL-compatible `libmmi-tlscrypto.so`.
- `r11/port/r8_pair.h` — generates fresh RSA/X509 pair record from iPhone `DevicePublicKey`.

Build env:

```
cd /home/dev/OBD2/.mmi_backup/carplay-dev/RX22-clean
export QNX_HOST=/tmp/opencode/qnx632/sdk/host/linux/x86
export QNX_TARGET=/tmp/opencode/qnx632/sdk/target/qnx6
export LWIP_ROOT=$PWD/r11/lwip
sh r11/build-qnx.sh "$PWD/build/r11-testNN"
```

MMI paths:

- Binary target: `/mnt/persistence/carplay-dev/mmi-carplay-live.testNN`
- MFi identity (not in git): `/mnt/persistence/carplay-dev/identity/` (`certificate.p7b`, `identity.pk8`)
- Crypto library (not in git): `/mnt/persistence/carplay-dev/libmmi-tlscrypto.so` (from `R11-pair-rx1-PR1.zip`, `cksum 3262183104 2309384`) and `/mnt/persistence/carplay-dev/random`
- Pair record (not in git, contains private keys): `/mnt/persistence/carplay-dev/pair.plist` (0600)

Run command (with saved pair record; no Trust prompt expected):

```
MMI_R8_PAIR=1 /mnt/persistence/carplay-dev/mmi-carplay-live.testNN \
  --receiver /mnt/persistence/carplay-dev/identity \
  /mnt/persistence/carplay-dev/pair.plist \
  /mnt/persistence/carplay-dev/libmmi-tlscrypto.so 106529
```

## 4. What works / key findings

### 4.1. USB mode and NCM

- iPhone starts in config 1; `APPLE_MODE4_REQUEST` (`0x52 index 4`) switches to config 6.
- `usbmux_select from=0 to=6` works; IPv6 neighbor / NCM works when USB does not stall (`NCM_IPV6_RESULT ... ipv6_neighbor=1`).
- NCM and IPv6 neighbor sometimes work/fail depending on USB state; test config 6 is pinned (`ncm_policy=pinned`).

### 4.2. Pair / Trust (solved)

- Do **not** send `SetValue UntrustedHostBUID` or `set_record_buid` on this iPhone (skipped in `r8_pair.h` / `lockdown.c`).
- Pair request is 4478 B (4 B length + 4474 B XML). The iPhone does not ACK partial Lockdown TCP data; it waits for the complete length-prefixed XML, then shows Trust / replies.
- Split into mux/TCP frames **≤218 B payload** (mux frame 254 B). A single 4514 B mux frame was not processed; QNX 4096 B bulk transfers timed out.
- Data frames must use **flags=0x10 (ACK)**; `PSH|ACK` (0x18) is rejected (`th_flags = 0x18, not TH_ACK(0x10)`).
- Duplicate ACK after SYN+ACK is required and retained.
- Pair succeeded (`pair_request_result=0`) after iPhone Trust confirmation.
- Pair record is saved after successful Pair by `pair_save()` in `stack_test.c` (atomic write, 0600, then 1.5 s pause). Subsequent runs verify `DevicePublicKey` and do not prompt Trust again.
- RSA-2048 key generation on SH4 takes ~20–30 s before the Trust dialog; normal, not a hang.

### 4.3. Lockdown / TLS progress

- **Test29** proved the protocol path:
  - `StartSession` OK (316 B XML = 218+102 B; response 390 B, `EnableSessionSSL=true`)
  - **TLS to lockdownd OK** (ClientHello / ServerHello / certificates / Finished)
  - `StartService com.apple.carkit.service` OK (264 B = 218+46 B; response 481 B)
  - `connect_carkit` OK to the CarKit service port
  - failed only on the second TLS because the old send gating blocked the second segment for non-lockdown ports.
- **Gating fix:** in `mmi_mux_host_send`:
  ```c
  if (in_flight && c->live && (c->live_extra || in_flight > 256u))
      return MMI_MUX_HOST_AGAIN;
  ```
  Non-live connections can now send multiple segments up to `peer_window`.
- **Attempt 3 of the 2026-12-29 autoloop** reached **`lockdown_step=connect_carkit`** (StartSession, lockdownd TLS, StartService, service connection OK), then failed on USB OUT timeout during service TLS.
- The second TLS to `com.apple.carkit.service` has **not yet completed** in a logged run.

### 4.4. USB stalls — current main blocker

- QNX `libusbdi` bulk OUT to the iPhone **randomly stalls/NAKs** for 0.5–45 s. With a 2 s write timeout this appears as:
  - `usb_bulk path=mux_out phase=completion rc=260 status=0x06000000 requested=254 actual=0 result=1`
  - followed by `usb_tx_done ... rc=-1` and `mux.host.error`.
- Sometimes a stalled transfer eventually completes with success (`dt=4025`, `dt=4162`, `dt=5592`, `dt=6058` ms) but the iPhone then does not reply — likely that segment was lost/corrupted; a 44 s stall in test25 caused an explicit mux TCP sequence gap (`handleMuxTCPInput th.th_seq=..., expected ...`) and RST.
- Mitigations already tried:
  - split Pair into 218 B segments,
  - RX drain thread (`phone.c.rxthread` / test32) — keeps draining IN but did not remove OUT stalls,
  - randomized per-process mux source ports (10000–49999) — avoids stale iPhone usbmux sessions from previous runs,
  - shortened USB write timeout (2 s) and Lockdown RPC timeouts (5 s),
  - automatic retry of `cp_carkit_open` (3 attempts inside one process) and an external shell loop (test34 binary).
- Autoloop results (17 attempts before stop, test34 binary with RX thread, 2 s timeout):
  - Attempt 3: reached `connect_carkit`, failed on service TLS USB timeout.
  - Attempts 1, 4–9, 12–14: `session_tls`, failed on USB timeout.
  - Attempts 10–11, 15: failed at `StartSession`.
  - Attempt 16: pair check OK, failed on 36 B ACK USB timeout.
  - Attempts 2, 17: failed at pair check.
  - **No run reached `iap2_path=paired_carkit`.**
- Current local working tree (not yet uploaded/run because MMI went off) is **test35 built locally**: reverted to single-threaded `pump()` + randomized source port, 2 s write timeout, 5 s RPC timeouts — hypothesis: concurrent `libusbdi` calls from RX thread + TX thread may contribute to stalls; also shorter timeout lets external loop retry fast.
- Debug instrumentation still in source:
  - `lockdown.c`: `ld_send_xml_len=... xml=...`
  - `phone.c`: `usb_tx_done t= dt= len= rc=`, `pump_rx ...`
  - `usbmux_host.c`: `tcp_tx mux= seq= ack= len= flags=`
  - `usb_qnx.c` / `phone.c`: `mux_rx=...`
  These help diagnose but produce verbose logs.

## 5. Today's test log summary (2026-12-29)

| Run | Result |
|-----|--------|
| test22 | Pair succeeded (Trust confirmed), pair record saved; StartSession initially blocked by 218 B gating bug |
| test29 | StartSession → lockdownd TLS → StartService → connect_carkit OK; failed second TLS due old gating |
| test30 | StartSession USB OUT stall 4 s, no response; retries failed on same host |
| test31 | StartSession slow 5.6 s but OK; lockdownd TLS client flight then USB OUT timeout 45 s |
| test32 | Added RX drain thread; attempt 3 reached TLS lockdownd but service/config path still stalled on OUT |
| test33 | Lockdownd TLS complete; StartService send stalled 45 s on USB OUT |
| test34 | Locked/unresponsive StartSession failures; USB state reset by replug |
| test35 | After replug + Trust confirm: GetValue 6.6 s; StartSession attempts 1/2 stalled; attempt 3 fast success; lockdownd ClientHello stalled 45 s |
| test36 | No replug; StartSession sent OK (1.2–2.3 s) but iPhone did not reply (stale mux sessions/source-port reuse suspected) |
| test37 | Randomized source ports + 5 s timeout; GetValue fast; StartSession attempt1 4.16 s no reply, attempt2 USB timeout 5.7 s |
| autoloop (test34 binary) | 17 attempts; best = attempt 3 `connect_carkit`; no `paired_carkit`; stopped at 18/20 |

No commits yet contain secrets; repo has source only.

## 6. Known pitfalls / do-not-do

- Do not remove the second ACK after SYN+ACK; do not set PSH on data frames.
- Do not send `SetValue UntrustedHostBUID` / `SystemBUID`.
- Never commit `certificate.p7b`, `identity.pk8`, `pair.plist`, private keys, raw iPhone logs or VIN.
- Do not assume 4096 B USB bulk OUT works; keep mux frames small / split.
- Do not leave the car battery draining: a weak-battery warning means stop/charge or start engine safely.
- MMI processes `vdev-medialaunch` / stock iPod were stopped for tests; restore or reboot MMI after experiments.
- `libusbdi` TX/RX concurrency and long NAK handling still need a reliable fix.

## 7. Next steps after MMI is back

1. **Check MMI SSH access:**
   - After the ignition/power cycle on 2026-12-29 ~21:32, `192.168.1.1:2222` refused connections while MMI was rebooting/off; the `lsd.sh` OpenSSH boot hook was **not reboot-tested**.
   - The SSH card README (`/home/dev/OBD2/.mmi_backup/ssh-card-2026-12-29/README.txt`) says: after MMI restart, reinsert the SD card into SD1 in a running MMI to copy/start OpenSSH and install the hook.
   - If `ssh mmi` does not work after MMI powers on: insert the SSH SD card, start MMI, verify `SSHCARD_OK` / port 2222, then re-check the hook in `/mnt/efs-system/lsd/lsd.sh` (backup `/mnt/persistence/openssh/backup/lsd.sh.pre-openssh`).
2. **Upload and run local `test35`** (single-threaded transport + random ports + 2 s timeout) and compare USB stall frequency vs test34. If it passes link, continue through NCM/iAP2.
3. If stalls persist, investigate QNX USB OUT NAK behavior (e.g., retry/reset per USB transfer, alternative transfer pacing, checking whether `libusbdi` allows concurrent IN/OUT without side effects, or hardware/cable).
4. Once `iap2_path=paired_carkit` is reached:
   - enable live (`cp_phone_carkit_ready`), NCM, iAP2 identification/authentication with local MFi identity + `libmmi-tlscrypto.so`,
   - AirPlay/control service, then display via `layermanager`/DM642,
   - validate real CarPlay video/audio and restore stock MMI after tests.
5. Keep updating this file and pushing every code change to GitHub.

## 8. Recovery / access notes

- Khadas credentials/key paths: `~/.ssh/id_ed25519_codebuff`; MMI key: `~/.ssh/mmi_ed25519`.
- Khadas after reboot: `ip rule add pref 100 from 192.168.1.201 lookup 100`.
- MMI `sshd`: OpenSSH 10.6p1 + jitter-egd from `/mnt/persistence/openssh/`; firewall rule via `pfctl` label `mmi_openssh`; SD card payload in `/home/dev/OBD2/.mmi_backup/ssh-card-2026-12-29/`.
- Do not delete old diaries/history; preserved docs:
  - `docs/30-samochody/a8-carplay-research-2026-12-21.md`
  - `docs/30-samochody/a8-mmi3gp-reloaded-2026-12-23.md`
  - `DZIENNIK.md`
  - `docs/30-samochody/dzienniki/audi-a8-d4.md`

---

## 9. GitHub research findings (2026-12-29, later evening)

Public projects reviewed (clones under `/tmp/opencode/research/`, not committed):

- **`johnsonliu51/audi-mmi3g-research`**
  - `main` / RX22: live CarPlay picture reported on K0742; `docs/field-results.md`, `docs/shared-research.md`.
  - Unmerged branch `research/rx35-rx36-usb`: `research/rx35/rx35.patch` (USBMux polling during video processing, 12 s ACK deadline for small live records, pairing-cache parent permission repair) and `research/rx36` (read-only PCI/controller survey; stock startup uses EHCI/OHCI host drivers).
  - Branch `r11-pairing-reliability`/PR1 documents earlier pairing timing experiments; ours already goes beyond it.
  - Open issue #2 points to `rtammekivi/mmi3g-endgame` (H.264/PCM/controls), and a comment points to `rivit98/audi-MMI-tools` (native Android Auto on MMI 3G+) and `josemalm32/bmw-cic-androidauto`.
- **`wdijahah/bmw-cic-mmi`** — GPL-3.0 `cpl/` wired+wireless CarPlay on BMW CIC (same QNX 6.3.2 SH4 / DM642 / NXP ISP1561-1562 class hardware). **Most valuable findings:**
  - QNX `io-usb` can **hang**: bulk transfers never complete while io-usb threads are idle and EHCI shows no error; io-usb reports no removal. They submit **all bulk URBs with `USBD_TIME_INFINITY`**, enforce timeouts in user space, keep bulk IN submitted across read timeouts (never driver-timeout/cancel it), and on bulk OUT timeout call `usbd_abort_pipe()` and wait for the completion. If OUT timed out and no IN completed for ~4.5 s they mark the link dead.
  - Recovery from a hung link: cycle EHCI port power off/on (`PORTSC` via PCI config/BAR), then as fallback SIGKILL `/sbin/io-usb`, disable controller interrupts/bus mastering, reset OHCI/EHCI, and respawn io-usb. Our A8 MMI uses NXP **ISP1561** (same vendor `0x1131`, family `0x1561/0x1562`); local docs confirm `io-usb` EHCI+OHCI. This recovery is not yet ported into our tree.
  - Their `usbmux.c` uses a dedicated reader thread, 48 KiB MTU, window `0x0200 << 8` (131072, same as our `MUX_WINDOW_UNIT 256`), one ACK after SYN+ACK, no per-send ACK wait; carkit stream writes are limited to **256-byte pieces**.
  - NCM: the communication interface interrupt endpoint must be read until `NETWORK_CONNECTION (connected=1)` **and** `CONNECTION_SPEED_CHANGE (down/up non-zero, 100 Mbit/s)` before bulk OUT; without it the phone takes no NCM bulk OUT and sends nothing. Also keep NCM bulk IN requests **≤16384 bytes**; 32768-byte NCM bulk IN reads crash io-usb regardless of notifications.
  - Lockdown: save the `EscrowBag` returned by Pair into the pair record; retry fresh lockdown connections if the phone resets the first connection right after the CarPlay mode switch (seen on iPhone 17 Pro Max); retry Pair while the phone returns `PairingDialogResponsePending`/`PasswordProtected` by closing/reopening the connection (~1 s); clear/regenerate pair record once on `InvalidHostID`/`InvalidPairRecord`.
  - FAQ: wired CarPlay not starting is almost always the cable (use a short USB 2.0 data cable; try several).
- **`shilapi/xcertplay` (DiPlay) 1.4.2** — current Kotlin reference for usbmux/Lockdown/CarKit: reader thread + synchronized writes, max frame 65536, 2 s USB write timeout, `StartSession`/TLS/`StartService` flow same as ours; `LockdownPairingClient` retries pending Pair on fresh connections and stores `EscrowBag`; `LockdownCarKitClient` keeps the lockdown session alive as long as the carkit stream is open. It sends `SetValue UntrustedHostBUID` before Pair (which our iPhone rejected, so we keep that skipped).
- **`rivit98/audi-MMI-tools`** — native Android Auto on MMI 3G+ (P1001); `docs/usb-stack.md` documents the same MMI io-usb/libusbdi behavior (single event thread, async bulk, `EBUSY` close/detach retry, media-launcher reset/detach races, `usbd_connect` wildcard), `docs/hw-vid-research.md` covers DM642 720p/800×480 limits and RAM patches. Useful later for display/audio/input; P1001 addresses must be re-confirmed on K0942.
- **`eeyrnt/openmmi-3gplus`** and **`rtammekivi/mmi3g-endgame`** — H.264 High Profile/DM642, PCM/controls references; endgame is 3G High (not 3G+), openmmi has desktop validation only.
- **`Ervins29/mmi3gp-carplay`** — GPL-3.0 scaffold (usbmux/lockdown/iAP2/AirPlay/lwIP layout), no implementation yet.

### Changes applied to our tree after research (local `test36`, built, NOT yet run)

- `r11/port/qnx_bulk_wait.h`: bulk URBs submitted with `USBD_TIME_INFINITY`; timeouts enforced in user space; on TX timeout abort pipe and wait up to 1 s for the completion (leave pending/quarantine only if callback never comes); completion diagnostics added.
- `r11/port/native/src/usb_qnx.c`: RX URB now submitted with `USBD_TIME_INFINITY`, stays pending across read timeouts (no 2 s driver timeout/cancel); removed the old 3.5 s RX stall abort; TX passes `usbd_abort_pipe`.
- `r11/port/stack_test.c`: NCM bulk_out uses the same infinity/abort bulk path.
- `r11/port/ncm_notice.h`: relaxed notification parser (removed strict `p[0]==0xa1` and `wIndex==3` checks) so iPhone `NETWORK_CONNECTION`/`CONNECTION_SPEED_CHANGE` notifications can actually make `notice_ready()` true instead of being counted as `ignored=1..4`.
- Local build: `build/r11-test36/mmi-carplay-live` (cksum `3000326697 564657`); not uploaded/run because MMI is off and SSH access needs the SD card/hook recovery.

### Recommended next steps from research

1. When MMI/SSH is back: upload/run test36; verify whether USB stalls disappear with `USBD_TIME_INFINITY` and whether NCM reports `ncm_notify=ready` (connected + speed) instead of `ignored`.
2. If USB still hangs: port BMW's io-usb recovery (EHCI port cycle via NXP ISP1561 PCI registers; fallback io-usb restart with Audi starter args `-c -d ehci -d ohci pindex=0,dis_sf,pindex=1,dis_sf`) and/or add a link-dead marker + fresh process retry.
3. Add EscrowBag to saved pair record; add fresh-connection retry after mode switch and pending Pair handling; keep carkit lockdown session alive if needed.
4. Try a different short USB 2.0 data cable/adapter; keep iPhone unlocked.
5. Later video/audio/input: use `rivit98/audi-MMI-tools` + `openmmi` findings for DM642 H.264 profile path and 800×480 RAM-patch caveats; confirm P1001 addresses on K0942.
