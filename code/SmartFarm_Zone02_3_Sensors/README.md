# Zone02: 3 soil-moisture inputs (Wokwi potentiometers)

- GPIO34: sensor 1; GPIO35: sensor 2; GPIO32: sensor 3; GPIO26: simulated pump LED.
- Code reads 10 ADC samples per sensor. It maps 0..4095 to 0..100%, then computes integer mean for Zone02.
- Existing topics/controls remain unchanged. `smartfarm/zone02/moisture` publishes the mean every 5 seconds, and existing thresholds/pump/alerts use that mean.
- Additional topics: `smartfarm/zone02/moisture/sensor1`, `/sensor2`, `/sensor3` publish each reading every 5 seconds.
- Heartbeat stays at 15 seconds; emergency and MQTT status remain unchanged.
- No Node-RED changes required for existing mean-moisture gauge/history. To view individual sensors, add MQTT In `smartfarm/zone02/moisture/+` and separate widgets/storage as needed.
- Reference INO has a DIFFERENT topic namespace (`farm/...`), demo logic, and heartbeat interval. Those were intentionally NOT copied, to avoid breaking the running SmartFarm integration.
- The uploaded diagram simulates analog sensors with potentiometers. ADC calibration and averaging strategy should be revisited for real soil probes.
- WARNING: Project source carries your existing MQTT credentials. Rotate them if shared publicly.

## Use
Open this folder in VS Code / PlatformIO, build, and launch the Wokwi simulator. Check serial monitor and MQTT subscription `smartfarm/zone02/#`.
