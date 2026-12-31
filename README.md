# PLC-to-SCADA-to-Phone Alarm System, with Ignition

An Allen-Bradley MicroLogix 1100 detects a vessel high-level condition, latches the alarm, trips the run circuit, and sends a push notification to a phone through an opto-isolated ESP32.

**Personal home lab project** · Built December 2026 · Jerry Vestal, Milan, TN

▶️ **Demo video:** [Watch the demo (1:46)](https://youtu.be/i4JBtCTdTEk)

![Panel photo](images/panel.jpg)

---

## What it does

| Step | What happens |
|---|---|
| 1. Normal run | Start/stop seal-in circuit runs the "machine" (green = running, red = stopped) |
| 2. Alarm | Vessel high-level input latches an alarm and trips the run circuit |
| 3. Notify | PLC relay output signals an ESP32 through an optocoupler, and the ESP32 sends a push notification |
| 4. Interlock | Start is blocked while the alarm is active |
| 5. Acknowledge | Operator ACK silences the horn and sends a "cleared" notification |
| 6. Restart | Alarm clears only after ACK **and** level back to normal; operator must press Start again (no auto-restart) |

## System architecture

```
Pushbuttons (24VDC)
      │
      ▼
MicroLogix 1100  ──(relay output O:0/2, 24VDC)──►  PC817 optocoupler
(RSLogix 500)                                           │  isolation
                                                        ▼
                                              ESP32 (3.3V logic)
                                                        │ WiFi / HTTPS
                                                        ▼
                                              Push notification (ntfy)
                                                        │
                                                        ▼
                                                      Phone
```

![Wiring diagram](images/wiring_diagram.png)

## Hardware

- Allen-Bradley MicroLogix 1100
- 24VDC DIN-rail power supply (NDR-120-24), terminal blocks, ferrules
- 22mm pushbuttons and pilot lights
- PC817 2-channel optocoupler isolation board
- ESP32 development board

## PLC logic (RSLogix 500)

**Structure:** input mapping → logic → output mapping

- **Input mapping:** physical inputs copied to B3 bits, so a failed input can be moved to a spare by editing one rung
- **Fail-safe stop:** Stop pushbutton wired normally closed (a broken wire stops the machine)
- **Seal-in circuit** with the alarm latch in series, outside the branch, to block restart
- **Alarm handling:** OTL/OTU latch, operator acknowledge, horn silence on ACK, clear only after ACK + level normal
- **Output mapping:** horn/notify command mapped to relay output O:0/2

| Address | Symbol | Purpose |
|---|---|---|
| B3:0/2 | HI_LVL | Vessel high level (mapped from I:0/2) |
| B3:0/3 | ALARM_ACK_PB | Acknowledge pushbutton (mapped from I:0/3) |
| B3:2/0 | ALARM_LATCH | Alarm latched |
| B3:2/1 | ALARM_ACKED | Alarm acknowledged |
| B3:1/2 | HORN_CMD | Horn / notify command, on until acknowledged |
| O:0/2 | ESP32_ALARM_OUT | Relay output to optocoupler |
| B3:0/4 | HMI_ACK | Ignition HMI acknowledge (set by HMI, cleared by PLC) |
| O:0/0 | START_LIGHT | Run status, read by Ignition as RUNNING |

### Ladder logic

![Ladder logic part 1](images/ladder_1.png.png)

![Ladder logic part 2](images/ladder__2.png.png)

![Ladder logic part 3](images/ladder_3.png.png)

📄 [Full ladder program printout (PDF)](images/ladder_logic.pdf)

## ESP32 firmware

[`PLC_Alarm_Notifier.ino`](PLC_Alarm_Notifier.ino) (Arduino IDE / C++)

- Reads the optocoupler output with an internal pull-up and debounce
- Sends one notification when the alarm turns on and one when it clears
- WiFi reconnect, HTTP retries, and serial diagnostics
- Credentials are placeholders: enter your own WiFi and notification server before uploading
  
## Ignition SCADA layer (added Dec 2026)

Ignition Maker Edition connects to the MicroLogix over EtherNet/IP and adds a
SCADA alarm screen alongside the phone notification.

- **Live tags** read from the PLC: RUNNING, HI_LVL, ALARM_LATCH, ALARM_ACKED
- **Alarm** configured on ALARM_LATCH (High priority, "Engine Room")
- **Perspective screen** with a live alarm table and a bound run/stop status indicator
- **HMI acknowledge button** writes HMI_ACK (B3:0/4) to the PLC *and* acknowledges
  the alarm in Ignition's alarm journal in one click

| Running | Alarm active | Acknowledged & cleared |
|---|---|---|
| ![Running](images/ignition_running.png) | ![Alarm](images/ignition_alarm.png) | ![Acked](images/ignition_acked.png) |

### PLC changes for the HMI acknowledge
- Rung 7: `ALARM_LATCH` AND (`ACK_PB` OR `HMI_ACK`) latches `ALARM_ACKED`
- Rung 12: `HMI_ACK` unlatches itself after use, a standard HMI pushbutton
  handshake so the bit can't stick on if the network drops mid-press

![HMI ack ladder](images/ladder_hmi_ack.png)

## Troubleshooting I worked through

- **Opto return wired to the wrong side:** caught in a schematic review that the optocoupler input return was tied to 24V+ instead of 0V, so the opto LED could never turn on
- **Input not responding:** traced to a missing DC COM return path; verified with a meter across the input and common
- **Intermittent alarm:** caused by a fine-strand jumper wire making poor contact; fixed with solid copper
- **Ladder errors:** a self-referencing output rung, and an OTE that needed to be an OTL for the acknowledge bit
- **ESP32 not detected:** charge-only USB cable; fixed with a data cable and the correct COM port / board selection
- **Method:** isolated faults stage by stage (input → logic → relay → opto → ESP32 → network) using the indicator at each point

## Skills demonstrated

Allen-Bradley ladder logic · seal-in and interlock design · alarm latch/acknowledge · I/O mapping · online editing (test/assemble) · 24VDC field wiring · optocoupler isolation · ESP32 / C++ · WiFi and HTTPS · systematic troubleshooting · Ignition SCADA (Perspective, alarming, tag binding, Python scripting) · HMI–PLC handshake logic

## Next steps

- [X] Ignition SCADA screen with alarm table and HMI acknowledge
- [ ] Self-hosted, access-controlled notification server
- [ ] Cellular (LTE-M) version for sites without WiFi
- [ ] Dedicated pushbuttons, PLC-driven panel buzzer, and a cleaned-up panel

---

*Home lab project for learning and demonstration. Not a certified safety system.*
