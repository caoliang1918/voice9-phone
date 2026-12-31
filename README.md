**English** | [简体中文](README_zh.md)

# Voice9 Phone

A cross-platform desktop SIP audio/video softphone built with Qt 6 + PJSIP.

## Features

### Core Calling

- SIP register/unregister (UDP / TCP transports, transport bound per account so in-dialog requests and REGISTER always travel over the same connection)
- NAT handling is delegated to the server: Via/Contact keep the local private address plus `;rport`, with no client-side self-traversal (no public address rewriting, no `;ob` / `;alias`), letting Kamailio `nathelper` detect NAT via received/rport — consistent with hardware phone behavior
- Local SIP ports use random 5-digit ports in the 1xxxx range (10000~19999, avoiding 5060); on bind failure a new port is picked automatically, UDP and TCP each independently
- Place and receive voice and video calls
- Incoming call ringing (local ringtone playback) and incoming call video preview
- Sends `180 Ringing` back to the caller
- Call duration timer (real-time in the status bar)
- Attended transfer and blind (busy) transfer — a target-number dialog during a call, with the two actions separated:
  - Attended transfer (negotiated): hold the original call → call the transfer target → once the target answers, bridge both legs via REFER + Replaces; this endpoint hangs up automatically after the bridge is established; if the target does not answer or the transfer is canceled, the original call is restored
  - Busy transfer: send REFER, then hang up immediately
- Call hold / resume
- Audio/video mute
- DTMF signaling (RFC 2833, inline dialpad during calls, sent on key press)

### Auto-Answer

- Timed auto-answer (configurable delay in seconds)
- FreeSWITCH `NOTIFY Event: talk` triggered auto-answer:
  a custom pjsip module intercepts unsubscribed NOTIFYs (which the stack would otherwise answer with 500),
  replies `200 OK` and picks up the ringing incoming call

### Call Recording

- Automatic recording once a call is established (PJSIP `AudioMediaRecorder`, mixed two-way audio)
- Recordings organized per day: `~/Documents/voice9-phone/record/YYYYMMDD/`
- File name format: `2026-08-18_22-38-00_caller_callee_tag.wav`
  - The tag prefers the `V9-CALL-ID` header carried in the INVITE (passed through by Kamailio), falling back to a millisecond timestamp when absent
  - For inbound calls the remote party is the caller and the local account the callee; reversed for outbound
- Recordings are kept for the last 30 days by default; expired files are cleaned automatically

### HTTP API (External Control)

- Built-in lightweight HTTP service (port **5070**, listening on localhost only) lets external tools drive registration and calls, with multi-account support:

| Endpoint | Method | Description |
|---|---|---|
| `/api/register` | POST | Register/update an account, body: `{"username", "display_name", "secret", "domain", "transport"}` (also accepts legacy `protocol`/`protocal`); `domain` may carry a transport prefix such as `tls:host:port` (case-insensitive); returns `account_id`, `transport`, `reg_state` |
| `/api/register` | DELETE | Remove an account, query: `?account_id=username@server` |
| `/api/unregister` | POST | Unregister an account (keeps its configuration), body: `{"account_id": "username@server"}` |
| `/api/invite` | POST | Place an outbound call, body: `{"called": "number", "account_id": "optional, defaults to the default account"}`; returns 409 when not registered |
| `/api/answer` | POST | Answer an incoming call, body: `{"username": "optional, answers the active call when omitted"}`; returns 409 when no call is ringing |
| `/api/hangup` | POST | Hang up the current call; returns 409 when no call is active |
| `/api/status` | GET | Lists registration state of all accounts (`accounts` array) and local UDP/TCP ports; keeps top-level `registered`/`username`/`server` fields for compatibility |

- Each account is uniquely identified by `account_id` (format `username@server`), returned in the register response and in the status `accounts` array
- Hand-written HTTP/1.1 parsing on top of QTcpServer (fixed length via Content-Length), no extra dependencies;
  unified JSON responses (`success` + `message`)

### Call Statistics

- A bar-chart button during calls opens a stats overlay (dark scrim + centered panel, Linphone-style), refreshed every second:
  - Codec (e.g. opus / 48 kHz), IP family, ICE state
  - Instantaneous up/down bandwidth (converted from RTCP byte deltas, kbits/s)
  - Send/receive packet loss ratio (RTCP SR/RR statistics)
  - Jitter buffer (mean inter-arrival jitter in the receive direction, ms)

### Logging & Storage

- Log files generated per day: `~/Documents/voice9-phone/logs/20260818.log`
- Logs kept for the last 5 days by default; date rollover and cleanup checked every minute at runtime
- Received SIP requests are logged: INVITE logs the full message (including SDP); BYE/ACK/CANCEL etc. log a request summary

### Data & Configuration

- Call history (incoming/outgoing/duration, persisted)
- Contact management
- Persistent settings for SIP accounts, transports, codec toggles, audio/video devices

### Audio & Video Calls

- **Audio calls**: default mode; SDP excludes video codecs (H.264/VP8) for compatibility with audio-only endpoints
- **Video calls**: optionally enabled; SDP includes the H.264 video codec
- **Dynamic codec management**: video codecs are temporarily disabled for audio calls and restored immediately after the call is initiated, leaving later video calls unaffected
- **Audio codec priority** (highest to lowest):
  - Opus (48 kHz, adaptive) — best quality, modern standard
  - G.722 (16 kHz wideband)
  - G.729 (8 kHz, 8 kbps) — low-bandwidth scenarios
  - PCMU/PCMA (G.711u/a) — universal fallback
- **Video codec**: H.264 (enabled only for video calls)
- **Runtime codec registration**:
  - G.729 (bcg729): requires `pjmedia_codec_bcg729_init()` at runtime
  - Opus: requires `pjmedia_codec_opus_init()` at runtime

### UI

- Implemented in QML: five views — dialpad, call screen (status bar, action buttons, video preview), call history, contacts, settings
- Linphone-style dark call screen: duration badge at top, avatar/contact info in the middle, round action buttons at the bottom (mute / speaker / video / hold / hangup), answer/decline for incoming calls
- Secondary buttons at the top-left of the call screen: dialpad (inline DTMF keyboard, aligned under the top bar) →
  transfer (attended/busy transfer dialog) → view bitrate (stats overlay)
- The status bar shows the registered account (SIP URI) at the top right
- Register/unregister merged into a single toggle button (shows Register / Registering... / Unregister / Re-register by state)

## Requirements

- Qt 6.4+
- CMake 3.22+
- PJSIP 2.17
- FFmpeg 8.x (Windows) / latest Homebrew build (macOS)
- macOS 12+ / Windows 10+

## Quick Start

Cross-platform launcher scripts handle process management and building.

### macOS

```bash
# Just run (stop old instance and launch, no rebuild)
./run.sh

# Rebuild and run
./run.sh build

# Restart (stop then launch)
./run.sh restart

# Clean build directory
./run.sh clean

# Show app status (PID and memory)
./run.sh status
```

### Windows

```bat
REM Just run
run.bat

REM Rebuild and run
run.bat build

REM Restart
run.bat restart

REM Clean
run.bat clean

REM Show status
run.bat status
```

## Build from Scratch

### macOS

```bash
# 1. Install dependencies
brew install qt ffmpeg bcg729 speex speexdsp opus

# 2. Build PJSIP (with G.729, Opus, H.264 support)
cd third_party/pjsip
chmod +x build_pjsip_macos.sh
./build_pjsip_macos.sh

# 3. Build the project
./run.sh build
```

### Windows

#### Step 1: Install required tools

| Component | Requirement | Install path |
|-----------|-------------|--------------|
| Visual Studio | 2022 with the "Desktop development with C++" workload | Default |
| Qt 6 | 6.4+, MSVC 2022 64-bit kit | `C:\Qt\6.8.3\msvc2022_64` |
| CMake | 3.22+ | Bundled with the Qt installer |

> **Optional**: OpenSSL x64 (enables SIP over TLS) — download from https://slproweb.com/products/Win32OpenSSL.html and install to the default `C:\Program Files\OpenSSL-Win64`

#### Step 2: Build PJSIP and its dependencies

Run in **CMD** (not PowerShell):

```bat
cd third_party\pjsip
build_pjsip_windows.bat
```

The script handles everything automatically (no manual downloads):

| Component | Version | Output path |
|-----------|---------|-------------|
| PJSIP | 2.17 | `C:\pjsip\include`, `C:\pjsip\lib` |
| FFmpeg | 8.1 shared | `C:\ffmpeg` (includes .lib and .dll) |
| bcg729 | 1.1.1 | `C:\pjsip\lib\bcg729.lib` |
| Opus | 1.4 | `C:\pjsip\lib\opus.lib` |

Build output layout:

```
C:\pjsip
├── include\    PJSIP + bcg729 headers
├── lib\        static libraries (pjsua2.lib, bcg729.lib, opus.lib, etc.)
└── dll\        runtime DLLs (FFmpeg) — copy next to the exe when deploying
```

#### Step 3: Build and run the app

```bat
set QTDIR=C:\Qt\6.8.3\msvc2022_64
run.bat build
```

`run.bat build` will:
1. Stop running instances
2. Configure CMake (`-DPJSIP_ROOT=C:\pjsip` + Qt prefix)
3. Incrementally build Release x64 with MSBuild
4. Deploy Qt runtime DLLs via `windeployqt6`
5. Copy FFmpeg DLLs next to the exe
6. Launch the app

#### Deployment

`build\Release\Voice9Phone.exe` plus the DLLs in the same folder form the distributable —
copy the whole `build\Release` folder to a target machine and it runs (no runtime installation required).

#### Build the installer (optional)

The counterpart of macOS's `package_macos.sh` is `package_windows.bat`:

1. Download and install [Inno Setup 6](https://jrsoftware.org/isdl.php)
2. Run:

```bat
package_windows.bat [version]
```

Same flow as macOS: Release build → deploy Qt/FFmpeg runtimes → generate installer.

Output: `dist\Voice9Phone-<version>-x64.exe` (same dist directory as the macOS DMG).

#### Troubleshooting

| Problem | Solution |
|---------|----------|
| `PJSIP root` cannot find headers | Confirm `C:\pjsip\include\pjsua2.hpp` exists; finish Step 2 first |
| `LNK1104 cannot open ws2_32.lib` | Visual Studio missing the "Desktop development with C++" workload |
| Missing DLL at runtime | Confirm `windeployqt6` ran successfully and FFmpeg DLLs were copied |
| Audio/video device lists empty | Windows Settings → Privacy → Microphone/Camera, allow desktop apps |

## Project Structure

```
voice9-phone/
├── CMakeLists.txt          # Build configuration
├── src/
│   ├── main.cpp            # Application entry
│   ├── app/                # App bootstrap (PJSIP mainThreadOnly + event polling)
│   ├── sip/                # SIP protocol layer
│   │   ├── SipEndpoint     # PJSIP endpoint: transports, NOTIFY interception module
│   │   ├── SipAccount      # Account registration (bound to UDP/TCP transport)
│   │   ├── SipCall         # Single call: state, timing, media, transfer, audio stats
│   │   └── CallManager     # Call orchestration: inbound/outbound, auto-answer, history
│   ├── media/              # Audio/video device management
│   ├── net/                # Local HTTP API server (ApiServer, port 5070)
│   ├── ui/                 # QML UI and data models
│   ├── config/             # Configuration (QSettings persistence)
│   └── utils/              # Utilities (logging, storage directory management, etc.)
├── resources/              # Assets (ringtones, icons, translations)
└── third_party/pjsip/      # PJSIP build scripts and install directory
```

## Technical Notes

- **PJSIP + Qt event loop integration**: `mainThreadOnly` enabled, driving
  `libHandleEvents` and call timing via polling to avoid cross-thread callback crashes and timer issues
- **NOTIFY interception**: a custom `pjsip_module` (priority
  `PJSIP_MOD_PRIORITY_TSX_LAYER + 1`) catches unsubscribed NOTIFYs within dialogs and replies 200 OK,
  instead of the stack's default 500
- **Transport binding**: for TCP registration, `AccountConfig.sipConfig.transportId` binds the TCP
  transport so in-dialog requests such as BYE leave over the original connection —
  compatible with SBCs validating RFC 5626 outbound flows
- **NAT strategy (client self-traversal disabled)**: by default PJSIP learns the public mapping from
  registration responses and rewrites Via/Contact to public addresses, appending `;ob` (RFC 5626
  outbound) and empty `;alias`, which defeats server-side (Kamailio) NAT detection and breaks
  signaling routing. This project explicitly disables `natConfig.contactRewriteUse` /
  `viaRewriteUse` / `sipOutboundUse` and `pjsip_cfg()->endpt.req_has_via_alias`, keeping Via/Contact
  private and delegating all NAT handling to the server
- **Pre-sent auth credentials**: PJSIP is rebuilt with `PJSIP_AUTH_HEADER_CACHING` /
  `PJSIP_AUTH_AUTO_SEND_NEXT` (mirrored in the app's CMake to avoid struct ABI mismatch from
  conditional compilation), so subsequent requests within the same auth session proactively carry
  Authorization, eliminating extra 401 challenges mid-call
- **Custom header parsing**: inbound INVITEs are scanned for the `V9-CALL-ID` header
  (`SipEndpoint::headerValueFromRxData`) from the raw message, used in recording file names
- **Storage management**: `StorageManager` centralizes log/recording directories with
  retention-based cleanup — logs in `~/Documents/voice9-phone/logs/`, recordings in
  `~/Documents/voice9-phone/record/`
- **Random local ports**: SIP transports never use fixed 5060; a port in 10000~19999 is chosen at
  each startup, retried with a new port if `transportCreate` fails; the actual bound port is
  queryable via `/api/status`
- **Built-in HTTP API**: `ApiServer` (QTcpServer) exposes register/unregister/invite/answer/hangup/status
  as six JSON endpoints with multi-account support (via `account_id`), reusing existing
  `AccountManager` / `CallManager` paths without extra threads
- **Dynamic codec management**: `SipCall` provides `saveVideoCodecPriorities()` /
  `disableVideoCodecs()` / `restoreVideoCodecPriorities()` — video codecs (H.264/VP8/VP9) are
  temporarily disabled for audio calls so the SDP carries no video codec (audio-endpoint
  compatibility), restored right after the call is initiated
- **Cross-platform launchers**: `run.sh` (macOS/Linux) and `run.bat` (Windows) provide unified
  run / build / restart / clean / status commands, handling process management and incremental
  builds automatically without manual CMake invocations

## License

[MIT](LICENSE)

---

简体中文文档见 [README_zh.md](README_zh.md)。
