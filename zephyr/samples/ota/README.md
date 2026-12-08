# Spotflow OTA sample

This sample connects to Spotflow over MQTT and demonstrates the public OTA API in a minimal
application. Main firmware updates are handled automatically by the device module; the
sample wires up the required callbacks and performs a **demo-only** image confirmation on
boot.

This sample uses MCUboot. For TI CC35X1 with PSA FWU, follow the
[TI OTA guide](https://docs.spotflow.io/guides/texas-instruments/ota) using the
[Wi-Fi PSA sample](../ota_psa) or [BLE OTA profile](../ble#ota-on-lp-em-cc35x1).

**Full SDK documentation:**
[Over-the-air updates with Zephyr](https://docs.spotflow.io/guides/zephyr/ota-zephyr)

**Create a test deployment:**
[Deploy Over-the-Air (OTA) Updates](https://docs.spotflow.io/using-spotflow/guides/ota)

## What this sample implements

| `main.c` symbol | Behavior |
|---|---|
| `confirm_unconfirmed_main_firmware()` | On boot, confirms immediately if phase is `UNCONFIRMED` |
| `spotflow_on_main_firmware_update_progressed()` | Logs phase, pause flag, and result |
| `spotflow_on_handle_firmware_update()` | Stub for delegated firmware — logs and returns `FAILED` |
| `spotflow_on_update_canceled()` | Logs cloud cancellation |

`prj.conf` enables `CONFIG_SPOTFLOW_OTA_AUTO_HANDLE_MAIN_FIRMWARE=y` so the device module
downloads main firmware, requests an MCUboot test upgrade, and reboots without custom code
in the sample.

> **Production note:** This sample confirms the new image as soon as it boots into
> `UNCONFIRMED`. Replace `confirm_unconfirmed_main_firmware()` with your own validation
> logic before calling `spotflow_confirm_main_firmware_image()`.

## Requirements

- Board with [partitions needed for MCUboot](https://docs.mcuboot.com/readme-zephyr.html).
  The sample was tested on the NXP FRDM-RW612 and FRDM-MCXN947.
- MCUboot in a **rollback-capable** mode (swap using offset/move/scratch, or direct XIP / RAM load with revert).
- Network connectivity. On boards that support both Wi-Fi and Ethernet, the sample uses
  Wi-Fi by default. Set `CONFIG_SPOTFLOW_USE_ETH=y` to select Ethernet.

## Set up workspace

For PIC32CK GC01 Curiosity Ultra and SAM E54 Xplained Pro, follow the
[Microchip OTA guide](https://docs.spotflow.io/guides/microchip/ota) for workspace setup,
building, flashing, and deploying an update. After `west update` and before sysbuild,
[apply the required driver patches](https://docs.spotflow.io/guides/microchip/setup#apply-the-driver-patches).
Both boards require the GMAC G1 Ethernet patch. PIC32CK GC01 also requires the NVMCTRL G3
flash patch.

For other boards, set up a Zephyr workspace with the Spotflow module using the
[Create West Workspace](https://docs.spotflow.io/quickstart/zephyr#create-west-workspace)
step of the Zephyr quickstart.

If the virtual environment is not activated, activate it:

```bash
# .venv/Scripts/Activate.ps1 in PowerShell
source .venv/bin/activate
```

Navigate to the sample directory:

```bash
cd modules/lib/spotflow/zephyr/samples/ota
```

> **Note:** If the directory doesn't exist, use `cd spotflow/zephyr/samples/ota` instead.

### Credentials

Create a new credentials file from the template:

```bash
cp credentials-sample.conf credentials.conf
```

Set the Spotflow device ID and ingest key in `credentials.conf`. For Wi-Fi, set the
SSID and password as well. Leave those two fields empty when using Ethernet.
CMake merges this file automatically, and Git ignores it.

## Build and flash

For example, to build and flash the sample on FRDM-RW612, run these commands from the
sample directory with the Python virtual environment activated.

```bash
west build --sysbuild --board frdm_rw612 --pristine
west flash
```

## Try an OTA update

After you flash the sample to the board, follow these steps:

1. Wait for the device to connect (watch serial logs for network and MQTT readiness).
2. Make a visible change, such as adding `LOG_INF("Hello, OTA updates!")`, and rebuild the sample.
3. Follow the instructions in the [OTA update deployment guide](https://docs.spotflow.io/using-spotflow/guides/ota) to upload the new firmware image to the [portal](https://app.spotflow.io/) and create a deployment targeting this device.
   Use `ota/zephyr/zephyr.signed.bin` from your build directory. The default signing key is suitable for testing only.
   When creating the deployment, keep the *Main firmware* toggle selected so that the update is handled automatically by the device module.
4. Observe serial logs during download and reboot. You should see main-firmware progress
   lines such as `phase=DOWNLOADING` and `phase=PENDING_REBOOT`.
5. After reboot into the new image, the sample confirms automatically:

   ```
   Unconfirmed main firmware detected (phase=UNCONFIRMED), confirming via Spotflow OTA
   Main firmware confirmed successfully (phase=NOT_RUNNING result=1)
   ```

6. In the portal deployment view, wait for the device to move to **Succeeded**.

Do not log or share artifact URLs or OTA secrets from serial output. See the
[Zephyr OTA guide](https://docs.spotflow.io/guides/zephyr/ota-zephyr#security)
for logging guidance.

## Sample files

| File | Purpose |
|---|---|
| `prj.conf` | Enables Spotflow, OTA, auto main firmware, NVS settings, networking |
| `sysbuild.conf` | Enables MCUboot (`SB_CONFIG_BOOTLOADER_MCUBOOT=y`); default swap-using-offset mode |
| `sysbuild/mcuboot.conf` | Optional MCUboot log level |
| `boards/frdm_rw612.conf` | Board-specific network buffer tuning |
| `credentials-sample.conf` | Template for `credentials.conf` |
| `src/main.c` | Application callbacks and demo confirmation |

## Kconfig set by this sample

Besides the standard Spotflow and networking options, the sample enables:

```kconfig
CONFIG_SPOTFLOW_OTA=y
CONFIG_SPOTFLOW_OTA_AUTO_HANDLE_MAIN_FIRMWARE=y
CONFIG_SETTINGS=y
CONFIG_NVS=y
CONFIG_SETTINGS_NVS=y
CONFIG_FLASH=y
CONFIG_FLASH_MAP=y
CONFIG_STREAM_FLASH=y
```

`CONFIG_SPOTFLOW_GENERATE_BUILD_ID` defaults to `y` on supported platforms and is required
for automatic main-firmware handling.

## Next steps

- Integrate OTA into your own application using the
  [Zephyr OTA device module guide](https://docs.spotflow.io/guides/zephyr/ota-zephyr).
- Implement `spotflow_on_handle_firmware_update()` if your manifests include non-main
  artifacts.
- SDK contributors: see
  [OTA implementation design note](../../docs/ota.md) for internal architecture.
