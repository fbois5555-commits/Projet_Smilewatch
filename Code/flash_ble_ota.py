"""
Flash SmileWatch1.bin over Bluetooth Low Energy (ST BLE OTA protocol) from Windows/Linux/macOS PC.

Usage:
    python flash_ble_ota.py SmileWatch1/Debug/SmileWatch1.bin
"""

import asyncio
import sys
from pathlib import Path
from bleak import BleakClient, BleakScanner

OTA_BASE_ADDR_UUID = "0000fe22-8e22-4541-9d4c-21edae82ed19"
OTA_CONF_UUID      = "0000fe23-8e22-4541-9d4c-21edae82ed19"
OTA_RAW_DATA_UUID  = "0000fe24-8e22-4541-9d4c-21edae82ed19"

CMD_APP_UPLOAD     = 0x02
CMD_UPLOAD_DONE    = 0x07
DEFAULT_OFFSET     = 0x007000  # 0x08007000


async def flash_ota(bin_path: Path, target_name: str = "STM_OTA", offset: int = DEFAULT_OFFSET):
    data = bin_path.read_bytes()
    if len(data) % 8 != 0:
        data += b"\xFF" * (8 - (len(data) % 8))
    print(f"Firmware: {bin_path} ({len(data)} bytes)")
    print(f"Scanning for BLE device '{target_name}'...")

    device = await BleakScanner.find_device_by_filter(
        lambda d, adv: (d.name and target_name.lower() in d.name.lower()),
        timeout=15.0,
    )
    if device is None:
        raise RuntimeError(f"Device '{target_name}' not found. Make sure the watch is powered and in BLE OTA mode.")

    print(f"Found {device.name} [{device.address}], connecting...")
    reboot_confirmed = asyncio.Event()

    def on_conf(_sender, payload: bytearray):
        if len(payload) > 0 and payload[0] == 0x01:
            reboot_confirmed.set()

    async with BleakClient(device) as client:
        await client.start_notify(OTA_CONF_UUID, on_conf)

        # 1. Start Application Upload at offset 0x007000 (big-endian 3 bytes)
        addr_bytes = offset.to_bytes(3, "big")
        await client.write_gatt_char(OTA_BASE_ADDR_UUID, bytes([CMD_APP_UPLOAD]) + addr_bytes, response=False)
        await asyncio.sleep(0.2)

        # 2. Stream firmware in chunks (safe chunk size = min(mtu-3, 240))
        mtu = getattr(client, "mtu_size", 23) or 23
        chunk_size = max(20, min(mtu - 3, 240))
        print(f"Uploading with chunk_size={chunk_size} (MTU={mtu})...")

        sent = 0
        total = len(data)
        for i in range(0, total, chunk_size):
            chunk = data[i : i + chunk_size]
            await client.write_gatt_char(OTA_RAW_DATA_UUID, chunk, response=False)
            sent += len(chunk)
            if (i // chunk_size) % 25 == 0 or sent == total:
                pct = (sent * 100) // total
                print(f"\rProgress: {sent}/{total} bytes ({pct}%)", end="", flush=True)
            await asyncio.sleep(0.035)

        print("\nFinalizing upload...")
        await asyncio.sleep(0.3)
        await client.write_gatt_char(OTA_BASE_ADDR_UUID, bytes([CMD_UPLOAD_DONE, 0x00, 0x00, 0x00]), response=False)

        try:
            await asyncio.wait_for(reboot_confirmed.wait(), timeout=5.0)
            print("OTA reboot confirmed! Watch is booting the new firmware.")
        except asyncio.TimeoutError:
            await client.write_gatt_char(OTA_BASE_ADDR_UUID, bytes([CMD_UPLOAD_DONE, 0x00, 0x00, 0x00]), response=False)
            try:
                await asyncio.wait_for(reboot_confirmed.wait(), timeout=5.0)
                print("OTA reboot confirmed! Watch is booting the new firmware.")
            except asyncio.TimeoutError:
                print("Upload sent (no confirmation indication received before disconnect).")


def main():
    if len(sys.argv) < 2:
        default_bin = Path(__file__).parent / "SmileWatch1" / "Debug" / "SmileWatch1.bin"
        bin_path = default_bin
    else:
        bin_path = Path(sys.argv[1])

    if not bin_path.exists():
        print(f"Error: binary not found: {bin_path}")
        print("In STM32CubeIDE, enable 'Convert to binary file (-O binary)' or generate SmileWatch1.bin.")
        sys.exit(1)

    asyncio.run(flash_ota(bin_path))


if __name__ == "__main__":
    main()
