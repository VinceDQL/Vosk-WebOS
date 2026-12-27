# Troubleshooting

## Audio Capture Issues

### No Audio Devices Found
**Symptom:** `voiceinput/getDevices` returns empty list.

**Solution:** Use ALSA fallback at `hw:0,10`. Verify with:
```bash
arecord -D hw:0,10 -f S16_LE -r 16000 -c 1 -d 5 test.wav
```

### Audio Stalls After First Frame
**Symptom:** `recordVoice` returns `300 precondition-not-satisfied`.

**Root Cause:** Voice services require specific initialization state.

**Workaround:** Use direct ALSA capture in the app, not LunaBus `recordVoice`.

## SSAP WebSocket Issues

### Connection Reset on Port 3000
**Symptom:** WebSocket fails to connect at `ws://TV_IP:3000`.

**Solution:** Use port 3001 with TLS: `wss://TV_IP:3001`

### Origin Rejected
**Symptom:** "Invalid origin" error.

**Solution:** Set WebSocket origin header to `file://`.

## Vosk Model Issues

### RAM Exhaustion
**Symptom:** App crashes or swaps during recognition.

**Solutions:**
1. Use int8 quantized models (~40MB RAM vs ~400MB for fp32)
2. Reduce model complexity: use `vosk-model-small-en-us-0.15`
3. Implement streaming with short windows to limit buffer usage

### Model Not Loading
**Symptom:** `vosk_model_new` returns NULL.

**Checklist:**
- Model files in correct directory: `/media/internal/.voxa/model/`
- Files: `am.wav`, `conf.txt`, `words.txt`, `fst.txt`, `model_type.txt`
- File permissions: 644 for files, 755 for directory
- Sufficient disk space (707MB free on user partition)

## Storage Constraints

### No Space for Model
**Symptom:** Model download fails with disk full.

**Check freespace:**
```bash
df -h /media/internal
```

**Free space:**
```bash
rm -rf /media/internal/cache/*
```

## Performance Limitations

### High CPU Usage
**Symptom:** TV struggles with 100% CPU on voice recognition.

**Solutions:**
- Reduce sample rate: 16000Hz is minimum for English
- Use smaller Vosk models
- Implement frame dropping: process only every N samples

### USB Mount Point
**Symptom:** USB device not found at `/mnt/usb`.

**Actual mount:** `/tmp/usb/sda/sda1`

**Check:**
```bash
ls /tmp/usb/
```