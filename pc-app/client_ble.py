#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
client_ble.py — client de secours du rover via BLE (Nordic UART Service).

Le firmware annonce "AstraRover" avec le service NUS :
  service  6E400001-B5A3-F393-E0A9-E50E24DCCA9E
  RX (write)        6E400002-B5A3-F393-E0A9-E50E24DCCA9E   PC -> rover
  TX (notify)       6E400003-B5A3-F393-E0A9-E50E24DCCA9E   rover -> PC

Meme protocole texte que le TCP 4242 (lignes '\n') + auth obligatoire :
  1re ligne = "auth <ROVER_TOKEN>"  -> reponse "ok auth", sinon "err auth"
  puis les memes commandes : ping / imu / dist / scan / move vx vy w / stop /
  speed / telemetry 1 / diag / reboot / flash <len> ...

pip install bleak
Usage :
  py client_ble.py --token ASTRA-...                  # interactif
  py client_ble.py --token ... --cmd "ping"           # commande unique
  py client_ble.py --addr AA:BB:CC:DD:EE:FF           # au lieu du scan par nom
"""

import argparse
import asyncio
import os
import sys

NUS_SERVICE = "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
NUS_RX = "6e400002-b5a3-f393-e0a9-e50e24dcca9e"   # write
NUS_TX = "6e400003-b5a3-f393-e0a9-e50e24dcca9e"   # notify
ADV_NAME = "AstraRover"


async def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--addr", help="adresse MAC du rover (sinon scan par nom '%s')" % ADV_NAME)
    ap.add_argument("--token", default=os.environ.get("ROVER_TOKEN", "***REMOVED***"))
    ap.add_argument("--cmd", help="commande unique a envoyer (ex. 'dist', 'move 30 0 0')")
    args = ap.parse_args()

    from bleak import BleakClient, BleakScanner

    addr = args.addr
    if not addr:
        print("Scan BLE (5 s) ...")
        dev = await BleakScanner.find_device_by_filter(
            5, lambda d, a: d.name == ADV_NAME, return_adv=True)
        if not dev:
            print("ERREUR : rover '%s' introuvable (advertising OFF ?)" % ADV_NAME)
            sys.exit(2)
        addr = dev[0].address if isinstance(dev, tuple) else dev.address
    print("Connexion a", addr, "...")

    buf = bytearray()
    loop = asyncio.get_event_loop()
    got = asyncio.Event()

    def on_notify(_, data):
        buf.extend(data)
        got.set()

    async with BleakClient(addr, timeout=15) as client:
        print("Connecte. Services:", [s.uuid for s in client.services])
        await client.start_notify(NUS_TX, on_notify)

        async def send_line(s):
            await client.write_gatt_char(NUS_RX, (s + "\n").encode(), response=True)

        async def recv_line(timeout=5.0):
            # lit une ligne '\n' dans le buffer de notifications
            end = None
            while True:
                try:
                    end = buf.index(0x0A)
                    break
                except ValueError:
                    got.clear()
                    try:
                        await asyncio.wait_for(got.wait(), timeout)
                    except asyncio.TimeoutError:
                        return None
            line = bytes(buf[:end]).decode(errors="replace").strip()
            del buf[:end + 1]
            return line

        await send_line("auth " + args.token)
        line = await recv_line()
        print("<-", line)
        if line != "ok auth":
            print("ERREUR : auth refusee (verifier ROVER_TOKEN / --token)")
            sys.exit(2)

        if args.cmd:
            await send_line(args.cmd)
            for _ in range(5):
                line = await recv_line(3.0)
                if line is None:
                    break
                print("<-", line)
            await send_line("stop")   # securite
            return

        print("Interactif — commandes: ping, imu, dist, scan, move vx vy w, stop, diag. Ctrl+C.")
        # ping regulier + lecture clavier non bloquante via thread
        import threading
        stop = threading.Event()

        def pinger():
            while not stop.is_set():
                stop.wait(10)
                if stop.is_set():
                    return
                try:
                    asyncio.run_coroutine_threadsafe(send_line("ping"), loop)
                except Exception:
                    return

        async def reader():
            while not stop.is_set():
                line = await recv_line(1.0)
                if line is not None:
                    print("<-", line, flush=True)

        threading.Thread(target=pinger, daemon=True).start()
        rt = asyncio.create_task(reader())
        try:
            while not stop.is_set():
                cmd = await loop.run_in_executor(None, input, "> ")
                if cmd:
                    await send_line(cmd)
        except (KeyboardInterrupt, EOFError):
            pass
        finally:
            stop.set()
            try:
                await send_line("stop")
            except Exception:
                pass
            rt.cancel()


if __name__ == "__main__":
    asyncio.run(main())
