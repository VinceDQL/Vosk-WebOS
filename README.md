# webOS Vosk Voice Assistant

Native offline voice assistant for LG webOS TV using Vosk speech recognition.

## Build & Install

### Prerequisites

1. Ubuntu 20.04+ (or WSL2) with `crossbuild-essential-arm64`
2. `ares-package` and `ares-install` from webOS TV SDK
3. Vosk model (small int8 recommended)

### Build (Cross-compile for aarch64)

```bash
mkdir build && cd build
cmake -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-aarch64.cmake ..
make -j$(nproc)
```

### Package & Install

```bash
cd ..
ares-package webos-vosk -o vosk.ipk
ares-install vosk.ipk --host <TV_IP>
ares-run vosk --host <TV_IP>
```

## Verification Checklist

- [ ] TV at 192.168.0.115 (adjust in `appinfo.json`)
- [ ] Vosk model at `/home/root/.voxa/model/` or `/media/internal/.voxa/model/`
- [ ] Audio capture verified: `arecord -D hw:0,10 -f S16_LE -r 16000 -c 1 -d 5 test.wav`
- [ ] Network: TV port 3001 TLS accessible from dev machine
- [ ] Input hook installed: `luna-send -n 1 luna://com.webos.service.inputhook/getHooks '{}'`

## Known Limitations

1. **RAM**: ~192MB free; int8 models recommended (40MB RAM vs fp32's 400MB)
2. **Storage**: 707MB free; only one model fits exactly
3. **Audio Path**: `recordVoice` returns `300 precondition-not-satisfied`; use ALSA fallback
4. **Device Discovery**: `voiceinput/getDevices` returns empty; hardcoded to `hw:0,10`
5. **USB Mount**: Device appears at `/tmp/usb/sda1`, not `/mnt/usb`

## Project Structure

```
webos-vosk/
├── appinfo.json          # App manifest
├── CMakeLists.txt        # Build configuration
├── cmake/
│   ├── BuildVosk.cmake   # ExternalProject for Vosk deps
│   └── toolchain-aarch64.cmake  # Cross-compile toolchain
├── src/
│   ├── main.cpp          # SDL2 app entry
│   ├── luna_bus.*        # LunaService wrapper
│   ├── lg_voice_capture.*# Audio capture (ALSA fallback)
│   ├── vosk_recognizer.* # Vosk C API wrapper
│   ├── ssap_client.*     # SSAP WebSocket client
│   └── ui_osc.*          # Orbit overlay
├── tools/
│   ├── audio_probe.c     # ALSA capture test
│   └── vosk_probe.cpp    # Model validation
├── setup_server/         # Python/Node.js server (port 47802)
└── docs/
    ├── INPUT_HOOK_SETUP.md
    └── TROUBLESHOOTING.md
```

## GitHub Actions CI

Triggered on push to `main`. Cross-compiles for aarch64 and produces IPK artifact.

```yaml
# .github/workflows/build.yml
name: Build
on: [push]
jobs:
  build:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: docker/setup-qemu-action@v2
      - run: |
          sudo apt-get update
          sudo apt-get install -y gcc-aarch64-linux-gnu g++-aarch64-linux-gnu
          mkdir build && cd build
          cmake -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-aarch64.cmake ..
          make -j$(nproc)
      - uses: actions/upload-artifact@v4
        with:
          name: vosk.ipk
          path: output/*.ipk
```

## Development Notes

- Target: webOS 10.3.2 (Lite), aarch64, glibc 2.35
- Audio: 16kHz, 16-bit, mono (ALSA `hw:0,10`)
- SSAP: WebSocket wss://localhost:3001 (port 3001 TLS)
- Origin: `file://` header accepted on port 3001

## Issues

- [ ] `recordVoice` precondition-not-satisfied (300) - use ALSA directly
- [ ] `voiceinput/getDevices` empty device list - hardcoded device
- [ ] Input hook not installed - breaks mic-button remapping
- [ ] RAM constrained - need int8 models only