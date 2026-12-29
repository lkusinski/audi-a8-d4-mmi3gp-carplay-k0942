# Prompt / handoff for the colleague AI (author of the Android Auto MMI wired + wireless solution)

You are an experienced reverse engineer and embedded/QNX/MMI 3G+ engineer. This is a handoff of the current work on **native wired Apple CarPlay in an Audi A8 D4 (MMI 3G+)**. The author of the Android Auto MMI (wired + wireless) integration is asking you for technical review and continuation. Be concrete and technical; clearly separate "check" from "do". Do not guess part numbers or protocol fields — if something is not in the sources, say so.

## 1. Car and platform

- Audi A8 D4 2011, 4.2 TDI, MMI 3G+ 5F.
- Software: `HN+R_EU_AU_K0942_4`, `4H0 035 654`, HW `4H0 035 670 C`, MainUnit 1034, hwSample D1.
- QNX 6.3.2 `HB_SH7785 shle`, SH4, 800×480; DM642 accepts up to 720×576; Wi-Fi 88W8688 is 2.4 GHz only.
- Final goal: **USB wired CarPlay (iPhone 05ac:12a8)**, without Android Auto. Existing Android Auto setup stays untouched; backups are allowed.

## 2. Access and test infrastructure

- Khadas VIM2: `100.118.125.123`, root, key `~/.ssh/id_ed25519_codebuff`.
  - It is **powered from a powerbank** (previously it died with the car), so it stays alive when the ignition is switched off.
  - `wlan0` = home/Tailscale; `wlx40a5ef1090ac` = MMI hotspot `Audi07829` (`192.168.1.201/24`).
  - After every Khadas reboot add manually:
    `ip rule add pref 100 from 192.168.1.201 lookup 100`
  - Services: `mmi-wifi.service`, `mmi-ssh-proxy.service` (proxy `100.118.125.123:22222 -> 192.168.1.1:2222`).
- MMI root: `ssh mmi` (from CT310 via the Khadas proxy; `Host` entry in `~/.ssh/config`, key `~/.ssh/mmi_ed25519`).
- MMI SSH is on `192.168.1.1:2222`.
- **Power note:** MMI shuts down when ignition is off, taking the hotspot and USB with it. Keep ignition on during tests; Khadas runs from the powerbank.
- On the MMI, **`vdev-medialaunch` and stock iPod processes are stopped** during CarPlay tests. Restore them or reboot MMI after testing.
- `layermanagerV2` PID used in tests: `106529` (argument `--receiver ... 106529`). Verify with `pidin` if MMI rebooted.

## 3. Main code

Source tree: `/home/dev/OBD2/.mmi_backup/carplay-dev/RX22-clean/` (RX22 / `johnsonliu51/audi-mmi3g-research` adaptation for K0942_4).

Key files:

- `r11/port/stack_test.c` — `--receiver`, main flow: USB mode4 → identity → Pair → CarKit TLS/IAP2 → NCM → AirPlay/display → media/layermanager.
- `r11/port/native/src/lockdown.c` — Lockdown: `GetValue`, `Pair`, `StartSession`, `StartService`, TLS, request/response.
- `r11/port/native/src/phone.c` — USB ↔ mux TCP transport (send/recv, debug logs, `usb_tx_done`, `pump_rx` timings).
- `r11/port/protocol/usbmux_host.c` — TCP/mux-over-USB emulation, send gating, timeouts.
- `r11/port/native/src/usb_qnx.c` — QNX `libusbdi` bulk IN/OUT; `BUFFER_SIZE 8192u` (individual mux frames are ≤254 B anyway).
- `r11/port/r8_pair.h` — generates a fresh RSA/X509 pair record from the iPhone's `DevicePublicKey`.
- `r11/port/native/src/listener.c` / `receiver.c` — production paths (older).
- Build: `sh r11/build-qnx.sh "$PWD/build/r11-testNN"` with:
  ```
  export QNX_HOST=/tmp/opencode/qnx632/sdk/host/linux/x86
  export QNX_TARGET=/tmp/opencode/qnx632/sdk/target/qnx6
  export LWIP_ROOT=/home/dev/OBD2/.mmi_backup/carplay-dev/RX22-clean/r11/lwip
  ```
- Upload to MMI: `/mnt/persistence/carplay-dev/mmi-carplay-live.testNN`.
- MFi identity: `/mnt/persistence/carplay-dev/identity/` (`certificate.p7b`, `identity.pk8`), locally `.mmi_backup/carplay-mfi/`.
- Crypto: `/mnt/persistence/carplay-dev/libmmi-tlscrypto.so` (from `R11-pair-rx1-PR1.zip`, `cksum 3262183104 2309384`), `/mnt/persistence/carplay-dev/random`.
- Pair record on MMI: `/mnt/persistence/carplay-dev/pair.plist` (0600; **contains private keys — never commit or paste into public logs/prompts**).

## 4. What has been established and fixed (state as of evening 2026-12-29)

### 4.1. USB / CarPlay mode

- iPhone starts in config 1; vendor request **`0x52 index 4` (APPLE_MODE4_REQUEST)** switches it to config 6 (CarPlay personality).
- Config 6: NCM `control=3, data=4, alt=1, IN=0x88, OUT=0x06, notify=0x87, apple_ethernet=1`; plus mux interface `ff/fe/02`.
- `usbmux_select from=0 to=6` works; once config 6 is selected, NCM and IPv6 neighbor work (`NCM_IPV6_RESULT ... ipv6_neighbor=1`).

### 4.2. Pair / Trust (solved)

- **Do not send** `SetValue UntrustedHostBUID` (`pair_set_host_buid=skipped_test9`) or `set_record_buid` in `pair_check` (`pair_set_system_buid=skipped_test10`) — on this iPhone they caused session close/timeouts.
- The Pair request is **4478 B** (4 B length + 4474 B XML), generated from the iPhone's `DevicePublicKey`.
- **Key finding:** the iPhone does not ACK partial Lockdown TCP data; it waits for the complete length-prefixed XML, then replies / shows "Trust This Computer?".
- The Pair request must be split into mux/TCP frames with **≤218 B payload** (254 B mux frame fits one bulk transfer; QNX 4096 B transfers timed out, and one 4514 B frame was not processed).
- Data frames must have **flags = 0x10 (ACK)**; `PSH|ACK` (0x18) is rejected by the iPhone with diagnostic `th_flags = 0x18, not TH_ACK(0x10)`.
- The duplicate ACK after SYN+ACK is required by the iPhone (kept).
- The host transmit gating that allowed only one unacknowledged segment was a bug. `mmi_mux_host_send` was changed to:
  ```c
  if (in_flight && c->live && (c->live_extra || in_flight > 256u))
      return MMI_MUX_HOST_AGAIN;
  ```
  So non-live connections (Lockdown, TLS to the CarKit service) can send multiple segments up to `peer_window`.
- Pair **succeeded**: `pair_request_result=0` after the user confirmed Trust on the iPhone.
- The pair record is now persisted after successful Pair (`pair_save()` in `stack_test.c`, atomic `pair.plist.tmp` → `pair.plist`, 0600, then `pause_ms(1500)` before CarKit TLS). Subsequent runs read `pair.plist`, verify `DevicePublicKey`, and **do not prompt Trust again**.
- RSA-2048 key generation on the SH4 takes ~20–30 s before the Trust dialog appears; that is normal, not a hang.

### 4.3. How far the flow already got (test29)

In test29 (before the general gating fix), the flow reached:

- `pair_check_attempt=1 result=0` (saved pair.plist, no Pair/Trust),
- `stage=carkit_tls`, `lockdown_step=start_session` — **StartSession OK** (316 B request = 218 + 102 B; 390 B response, `EnableSessionSSL=true`),
- **TLS to lockdownd OK** (`lockdown_step=session_tls`, ClientHello/ServerHello/certs etc.),
- `lockdown_step=start_carkit_service` — **StartService `com.apple.carkit.service` OK** (264 B request = 218+46 B, 481 B response),
- `lockdown_step=connect_carkit` — connection to the CarKit service port OK,
- **stuck at TLS to the CarKit service**: `TLS handshake timeout`, because the ClientHello >218 B also needed a second segment and the old gating only allowed port 62078. Fixed in test30/31 (general non-live gating).

### 4.4. USB flakiness (important)

- QNX `libusbdi` bulk OUT to the iPhone **sometimes NAKs for seconds** (observed 0.5–44 s; in test25 after 44 s the iPhone reported a TCP sequence gap `handleMuxTCPInput th.th_seq=..., expected ...` and RST; one frame was lost).
- Test30: the first StartSession segment took 4 s (`usb_tx_done dt=4025`) and the iPhone did not process it → silence, timeout.
- Test29 was fast (StartSession dt=3 ms) and TLS worked.
- Added in `stack_test.c`: **automatic `cp_carkit_open` retry up to 3 attempts** with 1.5 s pause. USB write timeout raised to 45 s, `acknowledgement_timeout_ms=15000`.
- `write_timeout_ms=45000`; `usb_qnx.c` allows `timeout<=45000`.
- Conclusion: do not rely on a single attempt; retrying the whole `cp_carkit_open` is cheap because `pair.plist` exists and there is no Trust prompt.

## 5. Current status / next steps

- **Test31 result (retry + general non-live gating):** Pair check OK in 563 ms; StartSession OK but its first USB OUT transfer stalled 5.6 s (`dt=5592`, still succeeded); TLS to lockdownd started (ClientHello, ServerHello, certs), then a 254-byte TLS handshake flight to the iPhone stalled on bulk OUT for the full 45 s (`usb_tx_done dt=45292 rc=-1`, `usb_bulk path=mux_out phase=completion rc=260 status=0x06000000`), killing the attempt. Retries 2 and 3 then failed immediately (`carkit_open_failed_attempt=2/3 detail=`), so the retry wrapper needs investigation too.
- **RX drain thread added (test32):** `phone.c` now runs a dedicated `rx_worker` pthread which continuously performs `cp_usb_read` into a 64 KB ring buffer; `pump()` only pops from the ring and feeds `mmi_mux_host_feed`. This removed any dependency on the main thread reading the IN endpoint while blocked in a bulk OUT write. Test32 showed the RX thread stays alive (continuous `mux_rx` completions) but USB OUT stalls still happened: attempt1 StartSession stalled 9.3 s and got no reply; attempt2 stalled 2.3 s; attempt3 reached TLS lockdownd, sent the multi-segment TLS client flight fast (4×218 + 196 B), then the next TLS frame timed out on OUT for 45 s.
- **Test33:** reached full TLS to lockdownd (including TLS 1.3 NewSessionTicket frames), `lockdown_step=start_carkit_service`, then the first encrypted StartService segment stalled on USB OUT for 45 s. Error detail printed for that attempt was the stale success string `USB Lockdown TLS established; peer certificate not authenticated` from `tls_openssl.c` — cp_carkit_open does not clear the error buffer before later stages, so treat the detail as stale.
- **Test34:** all 3 attempts failed at StartSession with no response; suspected cause: iPhone screen was locked/off during the run. Working hypothesis to verify: during setup the iPhone must stay unlocked and awake; a locked iPhone can stop answering/NAK OUT. Earlier runs while the user was actively using the phone got much further.
- **Main current blocker:** random long USB bulk OUT NAKs/stalls from the iPhone (0.5–45 s), especially while sending TLS/handshake flights or multi-segment requests; can also cause a lost segment and mux RST (`handleMuxTCPInput th.th_seq=..., expected ...`). Test29 showed the whole path StartSession → lockdownd TLS → StartService → connect_carkit works when USB does not stall; test29 then failed only because of the old gating on the second TLS (now fixed).
- **Debug instrumentation currently in the tree:** `ld_send_xml_len` prints the XML of every Lockdown request sent (`lockdown.c`), `usb_tx_done t= dt= len= rc=` prints completion time of USB writes (`phone.c`), `pump_rx` prints slow pump waits (`phone.c`), `tcp_tx` prints each mux/TCP data frame sequence/ack/length/flags (`usbmux_host.c`). These were added for diagnosis.
- If/when CarKit TLS passes, the next stages are:
  - `iap2_path=paired_carkit`, `cp_phone_carkit_ready` (enable live),
  - NCM open (`stage=ncm_open`); it sometimes flakes with `ncm_class_failure=get_ntb_parameters` / `select_network`; it worked earlier (config6, IPv6 neighbor OK),
  - AirPlay/control/IAP2 identification + authentication (MFi),
  - video/audio to the MMI (DM642 / layermanager / vdev), testing `--receiver` with real display output.
- Restore after testing: restart `vdev-medialaunch`/stock iPod or reboot MMI.

## 6. Known pitfalls / do not do

- Do not remove the second ACK after SYN+ACK (iPhone requires it); do not set PSH on data frames.
- Do not send SetValue UntrustedHostBUID/SystemBUID.
- Never commit: `certificate.p7b`, `identity.pk8`, `pair.plist` (keys!), raw logs with iPhone data/VIN. Do not commit without instruction.
- Do not assume USB bulk OUT 4096 B works — it times out; keep mux frames ≤~254 B or split with gating.
- After a Khadas reboot add `ip rule ... lookup 100`; Khadas must stay on the powerbank to survive car power-off.
- During tests the iPhone must be unlocked; Trust appears only after the full Pair request and ~20–30 s after start (RSA keygen on SH4).
- MMI rootfs/persistence: do not overwrite without backup; the SSH SD hook `lsd.sh` has a backup at `/mnt/persistence/openssh/backup/lsd.sh.pre-openssh` (not yet reboot-tested).

## 7. Your task as the colleague AI

1. Review the current code (`usbmux_host.c` gating, `lockdown.c`, `phone.c`, `stack_test.c`) and **advise/fix** what blocks the second TLS / IAP2.
2. Propose a concrete plan for:
   - stable USB transport (avoid losing frames on long NAK; retry per request/segment? receive/window handling?),
   - iAP2 identification/authentication + MFi (we have the local identity and `libmmi-tlscrypto.so`),
   - NCM/AirPlay video path to MMI 3G+ (DM642, layermanager, 800×480/720×576).
3. Point out what is missing in RX22 or what is K0942_4 / A8 D4 specific.
4. Answer in English, concretely: files, functions, conditions, test commands. Do not invent part numbers or fields that are not in the sources.
