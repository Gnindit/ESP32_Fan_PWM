# ESP32 fan control

Control both fan outputs from a local webpage or MQTT, and install newer firmware from [GitHub Releases](https://github.com/Gnindit/ESP32_Fan_PWM/releases). GPIO 27 and 14 retain 25 kHz PWM with 8-bit resolution.

## First installation

1. Copy `include/wifi_secrets.example.h` to `include/wifi_secrets.h` and fill in Wi-Fi and MQTT settings locally. The real file is ignored by Git. Leave `MQTT_SERVER` empty to use web control without a broker.
2. Confirm the physical ESP32 board and GPIO wiring. `esp32dev` is a generic ESP32 compile target; the actual board has not yet been identified. Do not flash an ESP32-S3/C3 or another board using this target.
3. Run `pio run -e esp32dev`. Install this local build once using USB after confirming the board and port. It saves the local Wi-Fi and MQTT configuration in NVS so later public releases can reuse it without embedding your credentials.
4. Open the serial monitor at 115200 baud. Visit the printed device IP, or `http://esp32-fan.local/` if your network supports mDNS.

Fan speed uses a 0–100% slider and **Apply speed**. Both outputs receive the same command. Commands from the webpage and MQTT are saved in NVS and restored at startup, including after firmware updates, before Wi-Fi connects. Unchanged commands do not rewrite flash. A fresh device starts at 0%; a full flash erase also clears the saved speed. A Wi-Fi outage keeps the last command active while reconnecting. The page shows commanded PWM, not measured RPM; whether 0% stops the fan depends on the fan.

There is no webpage or firmware-upload password, as requested for the home LAN. No access point is created. A per-boot request token is included automatically by the update page to reject requests from unrelated websites; it requires no login.

## MQTT

Configure `MQTT_SERVER`, `MQTT_PORT` (default 1883), `MQTT_TOPIC` (default `esp32/pwm`), and optional broker login in the ignored local header. Send a decimal integer **0–255** to the topic to set both outputs. The latest command from MQTT or the webpage takes effect. Reload the page to see MQTT changes. Invalid payloads are ignored.

Broker connection attempts are 10 seconds apart with short TCP and MQTT timeouts. An attempt can briefly delay HTTP handling. MQTT processing pauses while checking or installing updates, retaining the current fan command. Updates preserve the saved broker, topic, port, and login.

To change saved Wi-Fi/MQTT configuration, edit the local header and install a new local build. Local builds replace saved settings with the supplied values; public builds reuse NVS. A full flash erase clears the saved configuration, so a public firmware image alone cannot provision a fresh device.

## Update from GitHub

1. Open **Update firmware from GitHub** on the fan-control page.
2. Press **Check GitHub**. The page shows the installed version and the latest stable release.
3. If newer firmware is available, press **Install v…**. The ESP32 downloads the matching application itself and reports progress. It does not update automatically.
4. After the success message, wait a few seconds and return to fan control. The fans restore their saved setting after reboot.

The ESP32 needs Internet access, working DNS, and NTP time synchronization for certificate-verified HTTPS. The updater accepts only a newer stable `vMAJOR.MINOR.PATCH` (or `MAJOR.MINOR.PATCH`) release, not drafts or prereleases. Missing release assets produce an explanation while the build workflow runs. The repository currently needs its first published firmware release before this can be tested end to end.

Downloads are restricted to GitHub's HTTPS hosts, checked against a release manifest for project, board, chip, size, and SHA-256, then written into the inactive OTA slot. An invalid or interrupted image is not activated. Browser upload and GitHub operations share one lock. Keep USB available for recovery if an installed application cannot boot or reconnect; automatic rollback is not configured.

The existing `default.csv` partition layout is retained: two 1,310,720-byte application slots. The current build is close to this limit; packaging/build checks reject oversized updates. Partition tables and filesystems are never changed by OTA. Changing to larger slots would require a separately planned USB partition-table installation.

## Manual browser upload

The same update page also accepts a locally built `.pio/build/esp32dev/firmware.bin`. Choose the application image for the exact board; factory/merged binaries, partition tables, and filesystem images are not OTA application images. A successful upload restarts the controller. An incomplete/failed upload leaves the running application active. Manual upload is synchronous, so control/status requests pause during the upload.

## Publish a version

The local Git `origin` points to `https://github.com/Gnindit/ESP32_Fan_PWM.git`. No push or release is performed by editing this project.

The `Firmware` GitHub Actions workflow checks changes and builds `esp32dev-release` with **no local credentials compiled in**, even if a local header exists. After the source/workflow is pushed, publish a stable release on that source revision, using a new tag such as `v1.0.0`. The workflow embeds that tag and attaches:

- `esp32-fan-esp32dev.bin`: public application firmware.
- `esp32-fan-esp32dev.json`: matching version, target, size, and SHA-256 manifest.
- `SHA256SUMS`: checksum for manual verification.

The device uses these assets; GitHub's automatic source ZIP/TAR archives are not firmware. Wait for the workflow to finish before checking from the device. Release builds should be produced by CI, not by sharing the local credentials-bearing binary.

To validate packaging locally without publishing:

```sh
FAN_VERSION=v1.0.0 pio run -e esp32dev-release
python3 scripts/package_release.py --version v1.0.0
```

This produces ignored `dist/` assets. The release tag must match the version compiled into the image.

## Files and validation

- `src/main.cpp`: setup, loop, fan PWM, and control/status routes.
- `src/web_pages.cpp`: fan and OTA page HTML/CSS/JavaScript, compiled into the application; no filesystem upload.
- `src/ota_update.cpp`: manual upload, operation lock, and restart coordination.
- `src/github_update.cpp`: background GitHub release check and validated HTTPS download.
- `src/network_config.cpp`: private Wi-Fi/MQTT provisioning and NVS persistence.
- `src/mqtt_control.cpp`: broker connection and incoming commands.
- `include/`: module headers, policy, and local configuration example.
- `scripts/`, `test/`, `.github/workflows/firmware.yml`: versioning, packaging, host checks, and release automation.

CI runs OTA policy, configuration persistence, packaging, and webpage checks. Local compilation does not verify physical hardware or a device-to-GitHub update. The original sanitized MQTT baseline remains in local commit `357ee3e`.
