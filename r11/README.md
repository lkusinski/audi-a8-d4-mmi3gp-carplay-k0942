# RX20 for RX19 installations
Native 800x480 and optional 720x432 fallback. High Profile uses software AVC.
The install test exercises two native pictures. No claim of GPU video decoding.
Use while parked. Foreground soft keys NW Home, NE Select, SW and SE move focus.
Check for conflicting stock input. See MMI3G-Toolkit issue 19 for panel hypotheses.
The previous releases below describe historical limitations.

# RX19 for RX18b installations

Full 800x480 surface, 320x192 internal samples, optional GF scaled blit with CPU tile fallback. See display_scale and render_frames. Driver acceleration and performance require vehicle verification.

# RX18b for RX17 installations

Normalize child exit handling, recheck layer ownership and confirm guard liveness before presentation. Launch the independent display recovery process with QNX spawn. The platform check tests readiness, ping and clean shutdown before activation. Keep the layer checks and log display_failure by step. Vehicle validation pending.

# RX18 for RX17 installations

Launch the independent display recovery process with QNX spawn. The platform check tests readiness, ping and clean shutdown before activation. Keep the layer checks and log display_failure by step. Vehicle validation pending.

# RX17 for RX16 installations

Prepare the display recovery process before USB callbacks and decoder allocation. Keep the layer checks and log display_failure by step. Vehicle validation pending.

# RX16 for RX15c installations

The decoder allocation limit is 6.75 MiB. The platform self-test now uses four reference frames. SH4 simulation passed. Vehicle display testing is pending. Earlier sections cover past builds.

# RX15c timing fix for RX15b installations

Bound remaining time at each callback. SH4 request tests passed. Vehicle test pending.

# rx15b K0742 for rx15a installations

SH4 GCC 3.3.5 timing correction and preserved decoder self-test. No change to protocol, trust or timeout settings. Vehicle test pending.

# rx15a offline candidate for rx14 installations

SH4 GCC 3.3.5 regmove disabled for ih264d_compute_bs.c only. Original self-test preserved. Vehicle test pending.

# R11 pair-rx15 K0742 software video trial

High Profile 3.0/3.1 goes through the libavc callback, including the first
IDR. 720x432, 8-bit 4:2:0 low-delay input, up to 128 KiB per access unit.
6 MiB decoder allocation limit. Reuse unpack storage for I420 after conversion.
The platform check verifies a synthetic High 3.1 IDR and predicted picture
before activation. This does not test QNX display output. The USB path is unchanged.
The SH link discards only sections unreachable by relocations from main
and the unconditionally retained sections. Build in a path without spaces.
The older decoder sources are retained for historical reference only.
See port/libavc/PROVENANCE.md and the bundled tests.

# R11 pair-rx14 K0742 OEM video trial

rx13 received High Profile 100 level 30 and failed at Baseline-only configuration.
For one SPS/PPS pair with the supported SPS prefix (progressive 720x432,
8-bit 4:2:0, no custom scaling matrix), start the existing OEM player at
the first IDR without initializing the Baseline decoder. Preserve the true
AVC profile and parameter sets. The fixed 64 KiB sample slot still applies.
The reader checks format compatibility only. The OEM decoder must validate
the bitstream. Stop on failure. No firmware or USB changes.
OEM progress and layer activation are distinct from software decoded_frames.
Only a visual check on the vehicle can confirm visible output.

# R11 pair-rx13 K0742 media stream setup

Keep 3/4 and notification 0x87. Preserve signed and unsigned plist
representations of the 64-bit streamConnectionID only. Do not convert
other stream parameters. Recognize a Bluetooth handoff notification
without operating the car radio. Other unsupported commands retain 501.
Check ui_notice, setup_enter, stream_meta, setup_error, rtsp_reject,
control_failure and media_stage. No raw command strings or IDs are logged.
Vehicle validation pending. Earlier sections describe previous releases.

# R11 pair-rx12 K0742 projection setup

Retain rx11 NCM 3/4 and the original 720x432, 15 fps display.
Describe one full view, safe area and initial resource transfer policy.
Recognize modesChanged and requestUI as notifications on a permitted,
initialized control channel. No input injection or device setting changes.
Check rtsp_step, ui_notice, event_summary, timing_summary, media_stream,
media_stage, media_close, session_end and session_stop. Only fixed labels
and counters are emitted. Vehicle validation pending.

# R11 pair-rx11 K0742 notification lookup

Keep the rx10 test layout on 3/4 only. Find configuration 6 interface 3
alternate 0 directly through usbdi. Walk endpoint descriptors by address
and request the descriptor node. Use the configuration tree if the
interface helper is unavailable or returns no descriptor. A missing
endpoint node can use a direct, validated endpoint lookup. Reject changed
devices, interface mismatches, and wrong transfer types or sizes.
Only use descriptors supplied by the active control attachment.

Check ncm_notify_iface, ncm_notify_ep, ncm_notify_pipe and ncm_notify.
A lookup or validation error precedes any pipe open. A pipe failure logs
the driver return and errno. An opened pipe alone does not establish the
network. Verify notice completion, IPv6 and control counters separately.
Vehicle test pending. Older sections describe previous releases.

# R11 pair-rx10 temporary K0742 experiment

This build selects only configuration 6, control 3 and data 4 (alt 1),
interrupt IN 0x87, bulk IN 0x88 and OUT 0x06. No automatic fallback.
The rx9 5/6 receiver remains in the rollback set. This test build remains
installed across reboots until restored or replaced.

The interrupt read is submitted before selecting data alt 1. A positive
link event and nonzero speeds in both directions produce ncm_notify=ready.
A disconnect invalidates old speeds. A bounded wait (3000 ms or 64 reads)
reports unconfirmed and drains any pending request before trying bulk I/O.
Interrupt setup, malformed notification, removal and drain errors stop
activation. No change to the iAP2 or application timeouts. Test markers
include ncm_notice, ncm_notify, NCM_IPV6_RESULT, control_ncm and R11_SUMMARY.
Vehicle verification pending. Earlier sections describe earlier releases.

# R11 pair-rx9 field test

The automatic path opens the existing phone stream, starts pinned NCM 5/6,
and pumps the IPv6 interface before starting the iAP2 link and its timers.
Wait for a usable neighbor or 1800 ms, whichever comes first. Keep pumping
both paths if discovery takes longer. The control endpoint still needs a
verified link, valid local address, single usable peer and an active listener.
The rx8 retry limit and control timeout remain unchanged. Vehicle test pending.

Check iap2_begin, iap2_availability_to_start_ms, control_address and
control_path. TCP counters cover direct IPv6 TCP. Extension header traffic
is counted separately. mdns6 classifies up to 16 questions per multicast
query with bounded backward compression pointers, without logging names.
Query counts are packets. Service counts are questions. No DNS replies.

# R11 pair-rx8 field test

Keep NCM 5/6. While waiting for the first control SYN or admission, allow
one extra announcement of an available endpoint after its link ACK.
Wait 3000 ms, or 500 ms if another availability report arrived.
These are experimental thresholds. No change to the 30 s idle limit.
iap2_summary counts all availability messages and queued starts.
mdns6 reports direct multicast UDP queries and responses. Only the first
uncompressed question is classified for _airplay._tcp.local and
_carplay._tcp.local. No names or packet contents are logged.
Vehicle results pending.

# R11 pair-rx7 for Audi MMI 3G Plus

## K0742 network policy for this vehicle

Keep the validated NCM function on configuration 6, control 5, data 6,
alternate 1, bulk IN 0x89 and OUT 0x07. This profile also checks the
512-byte bulk endpoints, data protocol 1, USBMUX interface 1, MAC descriptor
and observed Ethernet layout. Do not fall back to 3/4. A missing, ambiguous
or changed network stops activation. Normal USB enumeration, pairing via
USBMUX and restoration of the prior USB configuration remain separate.

The rx5 unit reached IPv6 but saw no incoming control SYN. Rx6 had no
Ethernet traffic with 3/4. The next measurement separates USBMUX byte
acknowledgment from the iAP2 link ACK for the start message. Neither proves
application acceptance. The mdns6_in counter covers direct IPv6 multicast
UDP destination port 5353 after listener setup. It does not interpret DNS
or announce services. Vehicle validation remains pending.

## Historical rx6 experiment

## USB network selection on K0742

The rx5 run reached the control listener but did not observe a control SYN
during the 30 second window. The old field trial discarded the NCM function
with a notification endpoint on this dual-function USB layout. On the exact
synthetic layout rx5 picked 5/6 in both descriptor orders. Rx6 uses the same
ranking in the catalog and the standalone decoder. A CarPlay label takes
priority, then the Apple Ethernet configuration, then a notification endpoint.
Ties still block selection. The control number in the USB transport message
and the opened network use the same selected function.

Check ncm_binding, iap2_usb_transport, control_ipv6, control_ncm, control_summary
and decoded_frames on the vehicle. The IPv6 counters cover local delivery and
direct neighbor discovery messages after bind. No packet bodies or addresses
are logged by these counters. A matching transport layout in another receiver
is documented at https://github.com/shihabal3amri/DiPlay/issues/715 .
Vehicle validation and video remain pending.

## Earlier pair-rx5 notes

## Control connection test on K0742

The rx4 field run acknowledged all 204 bytes and then exited 52 with no decoded frames.
The control endpoint announcement now includes the same local network device ID
as the receiver info response. This is a compatibility experiment. The application
starts the control clock after preparing the display. Only aggregate connection
events are recorded. SYN counts cover TCP directly over IPv6 with no extension
headers. The listener continues to require the selected phone peer.
Check control_summary, control_ncm and receiver_error to distinguish a missing
TCP connection, an idle channel and a video failure. Vehicle verification is pending.

## Earlier pair-rx4 notes

## CarKit transport test on K0742

The rx3 vehicle run passed control_listener and entered video_session.
USBMUX timed out with 38 bytes pending. No frame was decoded. A delayed
cumulative ACK is a hypothesis. The device trace does not establish why the
ACK was missing. The live service now permits one more segment if at most
256 bytes remain outstanding, within a shared 16 KiB cap and the peer window.
The original five-second deadline stays in force. A terminal failure stops
the stream. A short poll can still return without progress. The receiver
services pending callbacks for up to 100 ms before NCM setup within the
existing early loop budget. Only bounded metadata is logged.
The QNX ntomulti-strip tool omits debug and static symbol tables to fit the application
volume with R11_COMPACT=1. Vehicle validation and video output remain pending.

## Earlier pair-rx3 notes

## Control listener test on K0742

The pair-rx2 vehicle run reached iAP2 authentication and stopped at control_listener
with exit 51. The pinned lwIP formatter produces uppercase FE80. The previous
endpoint parser rejected that prefix in a host reproduction. Pair-rx3 converts
hex digits to lowercase before validating and serializing the link-local address.
The test uses synthetic inputs with the pinned formatter and CSM encoder.
The receiver now separately reports formatting errors, invalid ports and rejected
endpoints. Check for stage=video_session and decoded_frames on the vehicle.
Video playback and the vehicle result for this build remain unverified.

## Earlier baseline and pairing work

This directory contains the complete R11 receiver source for HN+_CN_AU3G_K0742 on QNX 6.3.2, little-endian SH7785. It also contains the application updater scripts and the source for three supporting utilities.

**Verification on December 13, 2026.** The original clean1 receiver matched the 514,102-byte receiver on the prepared diagnostic card byte for byte before the pairing changes. The [field results](../docs/field-results.md) now include installation and two R11 clean1 phone sessions. The MFi credential-import interface and subsequent local identity loading passed a vehicle test. Full Lockdown pairing, peer MFi authentication and live CarPlay remain unverified. The consolidated importer requires separate vehicle regression testing.

### Historical pairing investigation

Local MFi import is a completed feature milestone on the test vehicle, with successful installer and receiver-open logs. The initial protocol blocker was the Lockdown pairing response at `phone_pair_check` (56) following the reported iPhone trust approval. See the [field evidence](../docs/field-results.md). The separate USB configuration-zero issue also requires validation.

Two pair-rx1 field runs stopped during transmission at 5.133 and 5.247 seconds.
Each had 512 bytes outstanding before the final response window opened.
The phone's advertised window was not logged, so the actual cause needs
confirmation on the vehicle.

The pair-rx2 candidate decodes and advertises USBMUX windows in units of
256 bytes, as in [usbmuxd device.c](https://github.com/libimobiledevice/usbmuxd/blob/master/src/device.c).
The 16 KiB local cap and one-segment-in-flight rule still apply. All writes,
the final cumulative ACK, and the response share the original Pair deadline
(45 seconds on the first attempt). Other requests retain their normal
five-second ACK limit. User approval, validation, retries and USB timers
are unchanged. Check `pair_peer_window_bytes`, `pair_tx_bytes` and
`write_remaining` before interpreting any reply timeout.

After a mode change or configuration selection, the receiver can observe a
zero configuration for up to ten polls, with a five-second scheduling budget.
It checks the bus, phone identity and network layout before accepting a new
snapshot. The observation code never writes a configuration. See the
[host comparison and diagnostic markers](../docs/field-results.md#pair-rx1-host-comparison).

The original binary digest and card checksums below describe clean1 only.
Build and test the modified receiver before use. The existing installer scripts
intentionally remain unchanged and will reject a changed binary until a new
verified application package is prepared. The [PR1 receiver](../public-review/README.md) was cross-compiled for SH4 and reproduced from the source archive. A vehicle trial and successful phone authentication remain pending.

## Check out the source

Use Git with submodules. GitHub's source ZIP omits the contents of the pinned lwIP submodule.

```sh
git clone --recurse-submodules https://github.com/johnsonliu51/audi-mmi3g-research.git
cd audi-mmi3g-research
```

For an existing checkout, run `git submodule update --init -- r11/lwip`. The pinned lwIP 2.1.3 commit is `6ca936f6b588cee702c638eee75c2436e6cf75de`.

## Check the source and run host tests

From the repository root, use Python 3.10+ and GCC.

```sh
python r11/check.py --cc gcc
```

The check compares the ordered list of 98 translation units with [build-inputs.json](build-inputs.json), checks 470 file digests after normalizing line endings, and runs synthetic pairing, USB configuration, NCM stream and PCM ring tests. The pairing fixture uses POSIX clocks and semaphores. Linux or Ubuntu under WSL is recommended. The tests use the R11 implementation and the shared fixtures in [tests](../tests/). These checks need no phone, credentials or QNX SDK.

## Cross-compile the receiver

Use a Linux host capable of running the 32-bit QNX 6.3.2 SDK tools. Set `QNX_HOST` and `QNX_TARGET` to your licensed SDK's host and target directories. The build uses the SH little-endian target and GCC 3.3.5 components.

```sh
export LWIP_ROOT="$(pwd)/r11/lwip"
sh r11/build-qnx.sh
sha256sum build/r11/mmi-carplay-live
```

The December 13 verification build produced the following SHA-256 digest.

```text
a41bfeafa604b39299b64095ab351d28ce3a1885a6ad8e9411a96cb5d0204d10
```

The build script compiles the receiver only. It uses [qnx-sources.txt](qnx-sources.txt) for link order. The earlier root-level portable receiver and build are preserved in Git history, not in the current checkout.

## Build environment checkpoint (December 13, 2026)

The developer prepared a Windows WSL2 Ubuntu environment, obtained the QNX Momentics 6.3.2 Linux installation image (`6.3.2-linux-200709062316.iso`), mounted it read-only and successfully started its InstallShield console installer. Installation stopped at the license-key prompt. The installed SDK, SH compiler, target libraries and cross-build have not yet been verified. SDK installation and cross-compilation are deferred pending a valid license and further testing.

On December 14 the developer used a separate available offline SDK to reproduce clean1 and build PR1. Both the PR1 receiver and its volume check matched the independent rebuild from the published source archive. Do not substitute the candidate binary into the original clean1 card package without updating and verifying the package. The SDK installer, license keys, credentials and private diagnostic data are not part of the repository.

## Source map

| Directory | Contents |
| --- | --- |
| [port/stack_test.c](port/stack_test.c) | R11 entry point, USB lifecycle, network stack and session reporting |
| [port/native](port/native/) | USB, pairing and authentication interfaces, control, display and H.264 |
| [port/protocol](port/protocol/) | iAP2, USBMUX, Lockdown framing and AVC conversion |
| [port](port/) | NCM framing, lwIP integration, media player, video routing and audio buffering |
| [card](card/) | Application updater, receiver launcher, and optional local identity-import script |
| [helpers](helpers/) | Source for the storage check, file synchronization and crypto self-test utilities |

## Scope and dependencies

The card scripts include the observed clean1 application/menu updater and optional local authorized identity importer. They check the original payload checksums and expect an existing project diagnostic environment and matching resident R7d menu. Copying this source tree to a blank SD card will not install the receiver. The importer contains no credentials and does not provide accessory authorization. Place the owner's authorized matching `identity.pk8` and `certificate.p7b` in the local SD card's root-level [mfi/](card/mfi/) folder before running the supported updater; the updater invokes the importer automatically. See [installation status and release requirements](../docs/install.md).

The source tree excludes firmware, the diagnostic bootstrap, the QNX SDK, owner credentials, phone records and vehicle logs. The PR1 application download additionally provides the compiled helpers, target runtime and menu assets. The development runtime used OpenSSL 1.1.1w with a separate SH build of its SHA-512 implementation. An authorized accessory identity and phone acceptance remain separate requirements for a live session.

See the [project license](../LICENSE), [third-party notices](../docs/licenses.md), [source references](port/PROVENANCE.md), [lwIP license](../licenses/lwIP-COPYING), [H264BSD license](port/native/vendor/h264bsd/LICENSE) and [Monocypher license](port/native/vendor/monocypher/LICENCE.md).
