# Matter-over-Thread Architecture on Proxmox VE

This document outlines the setup and architecture for running **Matter-over-Thread** alongside **Home Assistant Container** on Proxmox VE, using an **SMLIGHT SLZB-MR3U** network coordinator and a **UniFi** router.

---

## Architecture Overview

Because Home Assistant runs in a container environment without Supervisor/Add-ons, the Thread Border Router and Matter Controller run as dedicated Proxmox LXC containers.

```text
[ Matter-over-Thread End Devices (e.g., IKEA GRILLPLATS) ]
       │
       │  1. Thread Mesh (802.15.4 wireless radio / IPv6 packets)
       ▼
[ SMLIGHT SLZB-MR3U (<SLZB_IP>) ]
  ├─ Radio 1: Zigbee Coordinator ──────────► (Existing Zigbee Network)
  └─ Radio 2: Thread RCP (TCP Port <SLZB_THREAD_PORT>)
       │
       │  2. Raw Spinel Frames (TCP socket bridged via socat to /dev/ttyOTBR)
       ▼
[ LXC 1: OpenThread Border Router (<OTBR_LXC_IP>) ]
  └─ Bridges Thread wireless mesh ◄────────► Local Ethernet IPv6 (<ULA_PREFIX>::/64)
       │                                          │
       │  3. REST API (HTTP :8081)                │  4. IPv6 Matter Traffic
       │     (Network dataset & status)           │     (Routed via UniFi LAN)
       ▼                                          ▼
[ LXC 2: Home Assistant ] ◄───────────────► [ LXC 3: MatterJS-Server (<MATTER_LXC_IP>) ]
  ├─ OTBR Integration     5. WebSocket API    └─ Matter Controller (manages fabrics
  ├─ Thread Integration      (ws://:5580/ws)      & translates HA commands to Matter)
  └─ Matter Integration
```

---

## 1. Network Prerequisites (UniFi Router)

Matter operates strictly over **IPv6**, though an IPv6 WAN connection from your ISP is not required. Local Unique Local Addresses (ULA) and mDNS are sufficient.

* **IPv6 Interface Type:** Set to `Static` on your LAN/IoT network.
* **Gateway IPv6 / Subnet:** `<ULA_PREFIX>::1/64` (e.g., a private `fd00::/8` ULA range).
* **Router Advertisement (RA):** Enabled (Priority: `High`).
* **Wi-Fi Multicast Settings:** Ensure **Multicast Enhancement (IGMPv3)** is enabled and **Client Device Isolation** is disabled so mobile devices can discover the border router via mDNS (`_meshcop._udp`).
* **Proxmox LXCs:** All three LXC containers (`Home Assistant`, `OTBR`, and `MatterJS-Server`) must have their Proxmox network interface IPv6 mode set to **SLAAC**.

---

## 2. SMLIGHT SLZB-MR3U Configuration

* **Radio 1:** Configured as Zigbee Coordinator (unchanged).
* **Radio 2:** Flashed with **OpenThread RCP** firmware.
* **Mode:** Ethernet / TCP Socket server listening on port `<SLZB_THREAD_PORT>` at `<SLZB_SERIAL_SPEED>` baud with hardware flow control disabled.

---

## 3. OpenThread Border Router (OTBR) LXC

Deployed via Proxmox VE Community Scripts (`<OTBR_LXC_IP>`). Because the pre-compiled `otbr-agent` binary uses UART Spinel rather than direct TCP, `socat` bridges the network socket to a local virtual serial device.

### Virtual Serial Bridge (`/etc/systemd/system/socat-otbr.service`)
```ini
[Unit]
Description=Socat TCP to Serial Bridge for SLZB-MR3U Thread Radio
Before=otbr-agent.service
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
ExecStart=/usr/bin/socat -d -d pty,raw,echo=0,link=/dev/ttyOTBR tcp:<SLZB_IP>:<SLZB_THREAD_PORT>,nodelay,keepalive
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
```

### OTBR Agent Configuration (`/etc/default/otbr-agent`)
Exposes the REST API on `0.0.0.0:8081` for Home Assistant and sets required vendor metadata:
```text
OTBR_AGENT_OPTS="-I wpan0 -B eth0 --vendor-name SMLIGHT --model-name SLZB-MR3U --rest-listen-address 0.0.0.0 spinel+hdlc+uart:///dev/ttyOTBR?uart-baudrate=<SLZB_SERIAL_SPEED> trel://eth0"
```

---

## 4. MatterJS-Server LXC

Deployed via Proxmox VE Community Scripts (`<MATTER_LXC_IP>`).
* Listens on WebSocket port **`5580`** (`ws://<MATTER_LXC_IP>:5580/ws`).
* Stores Matter fabric credentials, node pairings, and commissioning certificates.

---

## 5. Home Assistant Integrations

Three integrations link the stack together inside Home Assistant:

1. **OpenThread Border Router:**
   * **URL:** `http://<OTBR_LXC_IP>:8081`
   * **Purpose:** Allows Home Assistant to read and manage the border router's active Thread dataset.
2. **Thread:**
   * **Configuration:** Set the generated Thread network (`<THREAD_NETWORK_NAME>`) as the **Preferred network** and enable **Used for Android + iOS credentials**.
   * **Purpose:** Stores Thread credentials in Home Assistant and syncs them to the Home Assistant Companion mobile app.
3. **Matter:**
   * **URL:** `ws://<MATTER_LXC_IP>:5580/ws`
   * **Purpose:** Connects Home Assistant to `MatterJS-Server` to commission and control Matter devices.

---

## 6. Commissioning New Devices

1. Connect smartphone to the main Wi-Fi network (with IPv6 SLAAC active).
2. In the **Home Assistant Companion** app: **Settings** > **Companion app** > **Troubleshooting** > **Sync Thread credentials**.
3. Put the Matter-over-Thread device into pairing mode.
4. Navigate to **Settings** > **Devices & services** > **Add integration** > **Add Matter device** > **No, it's new**, and scan the device's Matter QR code.

---

## Backup & Disaster Recovery Notes

To avoid re-pairing devices after a host failure, back up the following items securely (outside public repositories):
* **Proxmox LXC Backups:** Scheduled snapshots/backups of the `Home Assistant`, `OTBR`, and `MatterJS-Server` LXCs.
* **Active Thread Dataset TLV:** Exported via `ot-ctl dataset active -x` on the OTBR LXC.
* **MatterJS-Server Storage:** The data directory containing fabric keys and certificates inside the `MatterJS-Server` LXC.
