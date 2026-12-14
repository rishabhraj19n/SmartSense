# SmartSense: Fault-Tolerant IoT Building Monitoring System

ESP32-based building monitor (simulated in Wokwi) using FreeRTOS, MQTT and Node-RED, with offline ring-buffer storage for zero data loss.

## Live simulation
https://wokwi.com/projects/483207255162930177

## Circuit
![Circuit](docs/circuit.png)

## Architecture
![Architecture](docs/architecture.png)

## MQTT topics
| Topic | Direction | Purpose |
|---|---|---|
| rishabhrajj/smartsense/node1/data | device to broker | Sensor readings |
| rishabhrajj/smartsense/node1/status | device to broker | Online/offline |
| rishabhrajj/smartsense/node1/alert | device to broker | Alert events |
| rishabhrajj/smartsense/node1/cmd | broker to device | Commands from dashboard |

## Data format
```json
{"id":"node1","seq":128,"ts":1733990400,"temp":27.5,"hum":61.2,"motion":0,"light":2150,"buffered":false}
```

## Progress
- [x] Day 1: circuit, architecture, topic design
- [x] Day 2: FreeRTOS tasks and ring buffer
- [x] Day 3: WiFi and MQTT
- [ ] Day 4: Node-RED dashboard
- [ ] Day 5: offline sync, alerts, remote commands
- [ ] Day 6: testing and measurements
- [ ] Day 7: demo video and final README
