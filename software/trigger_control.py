"""Camera trigger control. Requires Windows and the FTDI D2XX DLL for USB mode."""
import ctypes as C
import json
import math
import os
from pathlib import Path
import time
import tkinter as tk
from tkinter import messagebox, ttk

TICK_HZ = 50_000_000
IDENTITY = 0x54524731
SETTINGS = Path(__file__).resolve().parent / "trigger_settings.json"


def crc_command(data):
    word = int.from_bytes(bytes(data) + b"\0", "little")
    crc = 0
    for bit in range(63, -1, -1):
        feedback = ((crc >> 7) ^ (word >> bit)) & 1
        crc = ((crc << 1) & 255) ^ (7 if feedback else 0)
    return crc


def command(op, address, value=0):
    body = bytes((0xAA, op, address)) + value.to_bytes(4, "little")
    return body + bytes((crc_command(body),))


def quantize(frequency, duty):
    if not 1 <= frequency <= 3_000_000:
        raise ValueError("Frequency must be 1 Hz to 3 MHz")
    if not 0 < duty < 100:
        raise ValueError("Duty must be between 0 and 100 percent")
    period = max(17, math.floor(TICK_HZ / frequency + 0.5))
    high = min(period - 1, max(1, math.floor(period * duty / 100 + 0.5)))
    return period, high


class Simulation:
    def __init__(self):
        self.reg = {0x10: 50000, 0x11: 25000, 0x12: 1000, 0x13: 0}
        self.running = False
        self.count = 0
        self.started = 0.0

    def read(self, address):
        if address == 0:
            return IDENTITY
        if address == 1:
            return 0x00010000
        if address == 0x20:
            self.update()
            return int(self.running)
        if address == 0x21:
            self.update()
            return self.count
        return self.reg.get(address, 0)

    def update(self):
        if self.running:
            elapsed = time.monotonic() - self.started
            pulses = int(elapsed * TICK_HZ / self.reg[0x10])
            if not self.reg[0x13] & 1:
                pulses = min(pulses, self.reg[0x12])
                self.running = pulses < self.reg[0x12]
            self.count = pulses

    def write(self, address, value):
        self.update()
        if address in self.reg and not self.running:
            self.reg[address] = value
        elif address == 0x14 and not self.running:
            p, h, n, mode = (self.reg[x] for x in (0x10, 0x11, 0x12, 0x13))
            if p < 17 or not 1 <= h < p or (not mode & 1 and n == 0):
                raise ValueError("Invalid device configuration")
        elif address == 0x15 and not self.running:
            self.count = 0
            self.started = time.monotonic()
            self.running = True
        elif address == 0x16:
            self.running = False

    def close(self):
        pass


class D2XX:
    @staticmethod
    def load_dll():
        dll_path = Path(__file__).resolve().parent / "ftd2xx.dll"
        return C.WinDLL(str(dll_path) if dll_path.exists() else "ftd2xx.dll")

    def __init__(self, serial):
        self.dll = self.load_dll()
        self.handle = C.c_void_p()
        self.check(self.dll.FT_OpenEx(C.c_char_p(serial.encode("ascii")), 1, C.byref(self.handle)))
        try:
            self.check(self.dll.FT_ResetDevice(self.handle))
            self.check(self.dll.FT_SetTimeouts(self.handle, 1000, 1000))
            self.check(self.dll.FT_SetUSBParameters(self.handle, 65536, 65536))
            self.check(self.dll.FT_SetLatencyTimer(self.handle, 2))
            self.check(self.dll.FT_SetFlowControl(self.handle, 0x0100, 0, 0))
            self.check(self.dll.FT_SetBitMode(self.handle, 0xFF, 0))
            time.sleep(0.02)
            self.check(self.dll.FT_SetBitMode(self.handle, 0xFF, 0x40))
            time.sleep(0.02)
            self.check(self.dll.FT_Purge(self.handle, 3))
            if self.read(0) != IDENTITY:
                raise RuntimeError("Selected FT232H is not trigger firmware")
        except Exception:
            self.close()
            raise

    @staticmethod
    def check(status):
        if status:
            raise RuntimeError(f"D2XX error {status}")

    @classmethod
    def search(cls):
        dll = cls.load_dll()
        total = C.c_ulong()
        cls.check(dll.FT_CreateDeviceInfoList(C.byref(total)))
        found = []
        for index in range(total.value):
            flags, kind, ident, location = (C.c_ulong() for _ in range(4))
            serial, description = C.create_string_buffer(64), C.create_string_buffer(128)
            handle = C.c_void_p()
            cls.check(dll.FT_GetDeviceInfoDetail(index, C.byref(flags), C.byref(kind),
                C.byref(ident), C.byref(location), serial, description, C.byref(handle)))
            if kind.value == 8 and serial.value and not flags.value & 1:
                found.append(serial.value.decode("ascii"))
        return found

    def close(self):
        if self.handle.value:
            self.dll.FT_Close(self.handle)
            self.handle = C.c_void_p()

    def write_bytes(self, data):
        sent = C.c_ulong()
        self.check(self.dll.FT_Write(self.handle, data, len(data), C.byref(sent)))
        if sent.value != len(data):
            raise RuntimeError("Short USB command write; reset the FPGA before reconnecting")

    def write(self, address, value):
        self.write_bytes(command(1, address, value))

    def read(self, address):
        self.write_bytes(command(2, address))
        result = bytearray()
        deadline = time.monotonic() + 1
        while len(result) < 8 and time.monotonic() < deadline:
            available = C.c_ulong()
            self.check(self.dll.FT_GetQueueStatus(self.handle, C.byref(available)))
            if available.value:
                size = min(8 - len(result), available.value)
                buf, got = C.create_string_buffer(size), C.c_ulong()
                self.check(self.dll.FT_Read(self.handle, buf, size, C.byref(got)))
                result.extend(buf.raw[:got.value])
            else:
                time.sleep(0.002)
        if len(result) != 8 or result[:4] != result[4:]:
            raise RuntimeError("USB response timeout or invalid reply")
        return int.from_bytes(result[:4], "little")


class App:
    def __init__(self):
        self.root = tk.Tk()
        self.root.title("Camera Trigger")
        self.root.configure(bg="#20232a")
        self.root.geometry("610x460")
        style = ttk.Style()
        style.theme_use("clam")
        style.configure("TFrame", background="#20232a")
        style.configure("TLabel", background="#20232a", foreground="#e6e6e6")
        style.configure("TButton", padding=6)
        style.configure("TEntry", fieldbackground="#30343d", foreground="#ffffff")
        self.device = None
        self.mode = tk.StringVar(value="USB")
        self.serial = tk.StringVar()
        self.frequency = tk.StringVar(value="1000")
        self.duty = tk.StringVar(value="50")
        self.count = tk.StringVar(value="1000")
        self.continuous = tk.BooleanVar(value=False)
        self.direction = tk.StringVar(value="Forward")
        self.status = tk.StringVar(value="Not connected")
        self.actual = tk.StringVar(value="")
        self.restore()
        self.save_job = None
        for variable in (self.mode, self.serial, self.frequency, self.duty,
                         self.count, self.continuous, self.direction):
            variable.trace_add("write", self.schedule_save)
        frame = ttk.Frame(self.root, padding=18)
        frame.pack(fill="both", expand=True)
        ttk.Label(frame, text="Camera Trigger", font=("Segoe UI", 18)).grid(row=0, column=0, columnspan=4, sticky="w", pady=(0, 16))
        ttk.Label(frame, text="Mode").grid(row=1, column=0, sticky="w")
        ttk.Combobox(frame, textvariable=self.mode, values=("USB", "Simulation"), state="readonly", width=14).grid(row=1, column=1)
        ttk.Button(frame, text="Search USB", command=self.search).grid(row=1, column=2)
        ttk.Combobox(frame, textvariable=self.serial, width=16).grid(row=1, column=3)
        ttk.Button(frame, text="Connect", command=self.connect).grid(row=2, column=2, pady=8)
        ttk.Button(frame, text="Disconnect", command=self.disconnect).grid(row=2, column=3)
        fields = (("Frequency (Hz)", self.frequency), ("Duty (%)", self.duty), ("Pulse count", self.count))
        for row, (label, variable) in enumerate(fields, 3):
            ttk.Label(frame, text=label).grid(row=row, column=0, sticky="w", pady=7)
            ttk.Entry(frame, textvariable=variable, width=18).grid(row=row, column=1, sticky="w")
        ttk.Checkbutton(frame, text="Continuous", variable=self.continuous).grid(row=5, column=2, sticky="w")
        ttk.Label(frame, text="Scan direction").grid(row=6, column=0, sticky="w")
        ttk.Combobox(frame, textvariable=self.direction, values=("Forward", "Reverse"), state="readonly", width=16).grid(row=6, column=1)
        ttk.Button(frame, text="Start", command=self.start).grid(row=7, column=0, pady=14)
        ttk.Button(frame, text="Stop", command=self.stop).grid(row=7, column=1)
        ttk.Label(frame, textvariable=self.actual, wraplength=550).grid(row=8, column=0, columnspan=4, sticky="w")
        ttk.Label(frame, textvariable=self.status, wraplength=550).grid(row=9, column=0, columnspan=4, sticky="w", pady=12)
        self.root.protocol("WM_DELETE_WINDOW", self.close)
        self.preview()
        self.root.after(500, self.poll)

    def restore(self):
        try:
            data = json.loads(SETTINGS.read_text(encoding="utf-8"))
            for name in ("mode", "serial", "frequency", "duty", "count", "continuous", "direction"):
                if name in data:
                    getattr(self, name).set(data[name])
        except (OSError, ValueError):
            pass

    def save(self):
        data = {name: getattr(self, name).get() for name in
                ("mode", "serial", "frequency", "duty", "count", "continuous", "direction")}
        SETTINGS.write_text(json.dumps(data, indent=2), encoding="utf-8")

    def schedule_save(self, *_):
        if self.save_job:
            self.root.after_cancel(self.save_job)
        self.save_job = self.root.after(500, self.save)
        self.preview()

    def preview(self):
        if self.device:
            return
        try:
            period, high = quantize(float(self.frequency.get()), float(self.duty.get()))
            self.actual.set(f"Preview: {TICK_HZ/period:.6f} Hz, {100*high/period:.3f}% duty, {high*20} ns high")
        except (ValueError, OverflowError):
            self.actual.set("Enter a valid frequency and duty cycle")

    def search(self):
        try:
            devices = D2XX.search()
            self.serial.set(devices[0] if devices else "")
            self.status.set(f"Found {len(devices)} available FT232H device(s)")
        except Exception as exc:
            messagebox.showerror("USB search", str(exc))

    def connect(self):
        if self.device:
            return
        try:
            self.device = Simulation() if self.mode.get() == "Simulation" else D2XX(self.serial.get())
            self.status.set(f"Connected to {self.mode.get()}; firmware {self.device.read(1):08X}")
            self.refresh()
        except Exception as exc:
            self.device = None
            messagebox.showerror("Connect", str(exc))

    def disconnect(self):
        if self.device:
            self.device.close()
        self.device = None
        self.status.set("Not connected")

    def refresh(self):
        if not self.device:
            return
        p, h = self.device.read(0x10), self.device.read(0x11)
        if p:
            self.actual.set(f"Actual: {TICK_HZ/p:.6f} Hz, {100*h/p:.3f}% duty, {h*20} ns high")
        running, emitted = self.device.read(0x20), self.device.read(0x21)
        self.status.set(f"{'Running' if running else 'Idle'} | completed pulses: {emitted}")

    def start(self):
        try:
            if not self.device:
                raise ValueError("Connect first")
            if self.device.read(0x20):
                raise ValueError("Stop the current run before changing parameters")
            period, high = quantize(float(self.frequency.get()), float(self.duty.get()))
            count = int(self.count.get())
            if not 1 <= count <= 0xFFFFFFFF:
                raise ValueError("Pulse count must be 1 to 4294967295")
            mode = int(self.continuous.get()) | (2 if self.direction.get() == "Reverse" else 0)
            for address, value in ((0x10, period), (0x11, high), (0x12, count), (0x13, mode)):
                self.device.write(address, value)
            self.device.write(0x14, 0)
            time.sleep(0.01)
            if self.device.read(0x10) != period or self.device.read(0x11) != high:
                raise RuntimeError("Configuration readback mismatch")
            self.device.write(0x15, 0)
            self.refresh()
        except Exception as exc:
            messagebox.showerror("Start", str(exc))

    def stop(self):
        try:
            if self.device:
                self.device.write(0x16, 0)
                self.root.after(100, self.refresh)
        except Exception as exc:
            messagebox.showerror("Stop", str(exc))

    def poll(self):
        try:
            if self.device:
                self.refresh()
        except Exception as exc:
            self.disconnect()
            self.status.set(str(exc))
        self.root.after(500, self.poll)

    def close(self):
        self.save()
        self.disconnect()
        self.root.destroy()


if __name__ == "__main__":
    App().root.mainloop()
