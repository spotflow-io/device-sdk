# Metrics example

In this example we are sending the Logs of the ESP32 to cloud.

## Configurations

The SDK reports the current cumulative TX and RX byte counts per network interface once per
`CONFIG_SPOTFLOW_METRICS_SYSTEM_AGGREGATION_INTERVAL` (60 seconds by default). Set the
aggregation interval to `0` to report them on each system metrics collection.

## Instructions for running the example.
- In your terminal run
```bash
idf.py create-project-from-example "spotflow/device_sdk:metrics"
```
- It will create a new project. Open the project folder and run

```bash
idf.py menuconfig
```
- In this fo into **Example Configuration** and add your wifi ssid and password.
- Then Go back into Main Menu and go into **Spotflow**, and add your device ID and Ingest ID from Spotflow Cloud.

### Running with qemu config
```idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.qemu"```

Now Flash the code to your controller and you can start seeing the logs appear on the spotflow.io.
