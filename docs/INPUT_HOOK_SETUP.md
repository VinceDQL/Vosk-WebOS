# Input Hook Setup

The LG webOS TV requires the `org.webosbrew.inputhook` service for mic-button remapping.

## Install Input Hook

```bash
# On the TV (via SSH or ares-run)
luna-send -n 1 pubsub.subscribe '{"service":"org.webosbrew.inputhook","method":"onKeyPress"}'
```

## Verify Installation

```bash
luna-send -n 1 luna://com.webos.service.inputhook/getHooks '{}'
```

Expected output:
```json
{
  "hooks": [
    {
      "id": "org.webosbrew.inputhook",
      "target": "com.voice.assistant",
      "key": "mic"
    }
  ]
}
```

## Register Hook

If not present, add to `/etc/inputhook.conf`:
```
{
  "hooks": [
    {"id": "mic", "target": "com.vince.vosk", "service": "org.webosbrew.inputhook"}
  ]
}
```

Then restart input services:
```bash
/sbin/initctl restart input-hook
```