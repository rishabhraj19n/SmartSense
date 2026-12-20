# SmartSense: Fault-Tolerant IoT Building Monitoring System

ESP32-based building monitor (simulated in Wokwi) using FreeRTOS, MQTT and Node-RED, with offline ring-buffer storage for zero data loss.

## Live simulation
<a href="https://wokwi.com/projects/483207255162930177" target="_blank" rel="noopener noreferrer">Open live simulation (Wokwi)</a>

## Live dashboard
<a href="https://rishabhraj19n.github.io/SmartSense/" target="_blank" rel="noopener noreferrer">Open live dashboard</a>

The page above shows the same data as the Node-RED dashboard, with live gauges and a chart. It reads the public MQTT broker, so data appears only while the Wokwi simulation is running. Press Run in the simulation first, then open this link. Controls are disabled on the public page, since anyone could send commands to a public topic.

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
{"id":"node1","seq":128,"ts":1733990400,"temp":27.5,"hum":61.2,"motion":0,"light":2150,"buffered":false,"alarm":0,"dropped":0}
```

## Commands and alerts

The device subscribes to the `cmd` topic and accepts:
- `{"led":1}` / `{"led":0}` / `{"led":2}` — force LED on/off, or return to automatic (follows PIR)
- `{"interval":5000}` — change the sampling period (2000–60000 ms)
- `{"limit":35}` — change the temperature alert threshold (°C)

When temperature exceeds the threshold, the device sounds a buzzer and publishes an alert to the `alert` topic (with 2°C hysteresis to avoid flicker). Alerts pass through the same ring buffer as sensor data, so an alert raised during an outage is still delivered once connectivity returns.

## Dashboard
![Dashboard](docs/dashboard.png)

The Node-RED dashboard shows live temperature, humidity and light gauges, a history chart, motion status and device online/offline state (via MQTT Last Will).

The **Missing readings** counter checks the sequence number of every incoming message. After a simulated network outage it stays at 0, and **Delivered from buffer** shows how many readings were stored on the device and uploaded afterwards, so the receiver itself confirms that no data was lost.

Flow file: [`dashboard/flows.json`](dashboard/flows.json)

## Test results

| Test | Result |
|---|---|
| 20s simulated outage | 0 readings lost, ~8-18 delivered from buffer after reconnect |
| 100s simulated outage | 0 readings lost (within 64-reading / ~128s buffer capacity) |
| 150s simulated outage | buffer overflow observed as expected: 13 readings lost (oldest overwritten once buffer capacity exceeded), confirming ~128s ring-buffer limit |
| Message rate | ~30 messages/min at default 2s sampling interval |


![20s outage test](docs/outage-test-clean.png)
![100s outage test](docs/outage_test_100s.png)
![150s overflow test](docs/outage_test_overflow.png)





## Progress
- [x] Day 1: circuit, architecture, topic design
- [x] Day 2: FreeRTOS tasks and ring buffer
- [x] Day 3: WiFi and MQTT
- [x] Day 4: Node-RED dashboard
- [x] Day 5: offline sync, alerts, remote commands
- [x] Day 6: testing and measurements
- [ ] Day 7: demo video and final README
