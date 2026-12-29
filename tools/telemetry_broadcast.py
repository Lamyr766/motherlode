"""
telemetry_broadcast.py: sends La Taupe's readings over WiFi twice a second, for the Pico W base station
and the Rover app on a Cardputer running Motherlode. Replaces the older file of the same name.

New: distance ahead, bump and battery are sent too, and a reading that stopped updating is listed in "old",
so a dead sensor can't pass for a steady one. Everything the base station reads is unchanged.

No ack, no retry, no password. Fine for a display, not for anything safety-critical: that's what the
hardware cutoff is for.
"""
import json
import socket
import time

BROADCAST_ADDR = "192.168.4.255"  # match the Pi access point's subnet
BROADCAST_PORT = 5005
HZ = 2
OLD_AFTER = 5.0      # seconds without an update
MAX_BYTES = 500      # the Pico base station reads at most 512

KEYS_TO_SEND = [
    "geiger_cpm", "geiger_usv_hr", "geiger_alert",
    "gas_raw", "gas_alert",
    "tilt_deg", "tilt_alert",
    "temp_c", "humidity",
    "tof_left_mm", "tof_right_mm", "bump_hit", "battery_voltage",
]


def make_packet(telemetry, now):
    payload = {k: telemetry[k]["value"] for k in KEYS_TO_SEND
               if k in telemetry and telemetry[k]["value"] not in (None, "None")}
    old = [k for k in payload if now - (telemetry[k]["updated_at"] or 0) > OLD_AFTER]
    if old:
        payload["old"] = old
    raw = json.dumps(payload, separators=(",", ":")).encode()
    while len(raw) > MAX_BYTES and payload.get("old"):   # keep the readings, trim the list
        payload["old"].pop()
        raw = json.dumps(payload, separators=(",", ":")).encode()
    return raw


def main():
    import shared_db
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    print(f"[telemetry_broadcast] broadcasting to {BROADCAST_ADDR}:{BROADCAST_PORT}")
    while True:
        try:
            sock.sendto(make_packet(shared_db.get_all_telemetry(), time.time()), (BROADCAST_ADDR, BROADCAST_PORT))
        except Exception as e:          # a busy database or a WiFi hiccup shouldn't end the service
            print("[telemetry_broadcast]", e)
        time.sleep(1.0 / HZ)


if __name__ == "__main__":
    main()
