# ESP32 Firmware Crash Recorder

Records why the firmware restarted and sends a report to the cloud.
Built with ESP-IDF v6.1.1, FreeRTOS and C. Simulated in Wokwi.

## Features
- Reads the reset reason
- Counts crashes and saves the last event in RTC memory
- Recovers from hangs using the task watchdog
- Enters safe mode after 3 crashes
- Sends reports using Wi-Fi and MQTT

## Test (fault injection)
- Hold the red button: forced crash
- Hold the blue button: stuck program

## How to run
1. Build: `idf.py build`
2. In VS Code, run "Wokwi: Start Simulator"

## Limitations
- Tested in simulation only
- Uses a public MQTT broker, so no private data is sent

##Images
![Circuit](images\Screenshot 2026-12-30 180730.png)
![Reports](images\Screenshot 2026-12-30 191133.png)