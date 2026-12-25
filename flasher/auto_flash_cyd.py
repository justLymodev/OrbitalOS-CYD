# -*- coding: utf-8 -*-
"""
LymoPhone Auto-Flasher (USB Hotplug Watcher for ESP32-2432S028R CYD)
1. Double-click LymoAutoFlasher.bat
2. Plug any CYD into USB -> automatically detects COM port & flashes OrbitalOS_FULL.bin!
3. Unplug & plug the next CYD -> flashes the next one automatically!
"""

import os
import sys
import time
import subprocess
import winsound
import importlib.util


def ensure_deps(pkgs):
    missing = [pkg for mod, pkg in pkgs if importlib.util.find_spec(mod) is None]
    if missing:
        print(f"[*] Установка недостающих модулей ({', '.join(missing)})...")
        subprocess.check_call([sys.executable, "-m", "pip", "install", "--quiet", *missing])


ensure_deps([("serial", "pyserial"), ("esptool", "esptool")])
from serial.tools import list_ports

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
FULL_BIN = os.path.join(BASE_DIR, "OrbitalOS_FULL.bin")

USB_HINTS = ("CH340", "CH341", "CH910", "CP210", "USB", "UART", "SILICON LABS", "WCH", "FTDI")


def get_usb_ports():
    ports = {}
    for p in list_ports.comports():
        desc = f"{p.description or ''} {p.manufacturer or ''} {p.hwid or ''}".upper()
        if "BLUETOOTH" in desc:
            continue
        if any(h in desc for h in USB_HINTS) or (p.vid is not None):
            ports[p.device] = p.description or "USB-Serial"
    return ports


def beep_ok():
    try:
        winsound.Beep(880, 110)
        winsound.Beep(1175, 160)
    except Exception:
        pass


def beep_err():
    try:
        winsound.Beep(320, 260)
    except Exception:
        pass


def flash_port(port, desc):
    print(f"\n[+] Обнаружен CYD на {port} ({desc})")
    print("[*] Стабилизация драйвера (0.8 сек)...")
    time.sleep(0.8)

    for baud in (921600, 460800):
        print(f"[*] Прошивка OrbitalOS_FULL.bin -> {port} (скорость {baud})...")
        t0 = time.time()
        cmd = [
            sys.executable, "-m", "esptool",
            "--chip", "esp32",
            "--port", port,
            "--baud", str(baud),
            "--before", "default-reset",
            "--after", "hard-reset",
            "write-flash", "-z",
            "--flash-mode", "dio",
            "--flash-freq", "40m",
            "--flash-size", "4MB",
            "0x0", FULL_BIN,
        ]
        rc = subprocess.call(cmd)
        if rc == 0:
            dt = time.time() - t0
            print(f"\n[ГОТОВО!] CYD на {port} успешно прошит за {dt:.1f} сек!")
            beep_ok()
            return True
        if baud == 921600:
            print("\n[!] Не удалось на 921600 (бывает на длинном кабеле), пробую 460800...")
            time.sleep(0.5)

    print(f"\n[ОШИБКА] Не удалось прошить {port}. Попробуй переткнуть кабель.")
    beep_err()
    return False


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    os.system("title LymoPhone Auto-Flasher (CYD USB)")
    if not os.path.isfile(FULL_BIN):
        print(f"[ОШИБКА] Не найден файл {FULL_BIN}!")
        input("Нажми Enter для выхода...")
        sys.exit(1)

    sz_mb = os.path.getsize(FULL_BIN) / (1024 * 1024)
    print("=" * 62)
    print("   LYMOPHONE AUTO-FLASHER  •  ORBITAL OS (ESP32 CYD)")
    print("=" * 62)
    print(f" Прошивка: {os.path.basename(FULL_BIN)} ({sz_mb:.2f} МБ)")
    print(" Режим: воткнул USB -> прошилось автоматически!")
    print(" Нажми Ctrl+C для выхода.")
    print("-" * 62)

    if "--check" in sys.argv:
        print("[OK] Self-check passed.")
        return

    flashed_ports = set()

    # Если плата уже воткнута при запуске — сразу прошиваем её!
    init_ports = get_usb_ports()
    if init_ports:
        for port, desc in sorted(init_ports.items()):
            flash_port(port, desc)
            flashed_ports.add(port)
        print("\n[->] Отключи прошитую плату и вставь следующую (или переткни для повторной прошивки)...")
    else:
        print("\n[->] Ожидание подключения CYD по USB...")

    while True:
        try:
            cur_ports = get_usb_ports()
            # Убираем из flashed_ports те, которые физически вынули из USB
            for old_p in list(flashed_ports):
                if old_p not in cur_ports:
                    flashed_ports.discard(old_p)
                    print(f"[-] {old_p} отключён. Жду следующий CYD по USB...")

            # Прошиваем любой новый появившийся порт
            for port, desc in sorted(cur_ports.items()):
                if port not in flashed_ports:
                    flash_port(port, desc)
                    flashed_ports.add(port)
                    print("\n[->] Отключи прошитую плату и вставь следующую...")

            time.sleep(0.45)
        except KeyboardInterrupt:
            print("\nВыход.")
            break


if __name__ == "__main__":
    main()
