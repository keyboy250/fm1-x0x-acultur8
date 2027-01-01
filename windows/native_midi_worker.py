"""Attended WinMM transport. Standard output carries only JSON protocol messages."""

import ctypes as C
from ctypes import wintypes as W
import json
import re
import sys
from threading import Lock
import time

from windows_midi_inventory import Inventory, _function
from windows_usb_events import UsbEvents, describe_transition


APP_PARENT = re.compile(r"USB\\VID_1209&PID_0001\\[^\\]+", re.I)
LOADER_PARENT = re.compile(r"USB\\VID_1209&PID_0002\\[^\\]+", re.I)
HANDSHAKE = [240, 0, 50, 69, 0, 0, 0, 64, 127, 247]
UPGRADE = [240, 34, 36, 53, 127, 247]


class InputCaps(C.Structure):
    _fields_ = [
        ("manufacturer", W.WORD), ("product", W.WORD), ("version", W.DWORD),
        ("name", W.WCHAR * 32), ("support", W.DWORD),
    ]


class OutputCaps(C.Structure):
    _fields_ = InputCaps._fields_[:-1] + [
        ("technology", W.WORD), ("voices", W.WORD), ("notes", W.WORD),
        ("channel_mask", W.WORD), ("support", W.DWORD),
    ]


def native_names(winmm, direction, count):
    caps_type, method = (InputCaps, "midiInGetDevCapsW") if direction == "input" else (OutputCaps, "midiOutGetDevCapsW")
    caps = _function(winmm, method, W.UINT, C.c_size_t, C.POINTER(caps_type), W.UINT)
    names = []
    for index in range(count):
        info = caps_type()
        if caps(index, C.byref(info), C.sizeof(info)):
            raise OSError(f"WinMM {direction} capabilities query failed")
        names.append(f"{info.name} {index}")
    return names


class MidiWorker:
    def __init__(self, inventory, usb, ports, names, emit, *, allow_upgrade=False):
        self.inventory = inventory
        self.usb = usb
        self.ports = ports
        self.names = names
        self.emit = emit
        self.opened = {}
        self.current = None
        self.sequence = 0
        self.phase = None
        self.application = None
        self.allow_upgrade = allow_upgrade
        self.upgrade_sent = False

    def physical_route(self, phase):
        found = {}
        for row in self.inventory.collect():
            route = row["usb"]
            if route and (APP_PARENT.fullmatch(route["pnpParent"]) or
                          LOADER_PARENT.fullmatch(route["pnpParent"])):
                key = (route["pnpParent"].upper(), route["usbLocation"].upper())
                found[key] = route
        if len(found) != 1:
            raise ValueError("Expected exactly one FM-1 application or loader on Windows")
        route = next(iter(found.values()))
        expected = LOADER_PARENT if phase == "loader" else APP_PARENT
        if not expected.fullmatch(route["pnpParent"]):
            raise ValueError("Unexpected FM-1 mode in Windows inventory")
        if self.application and route["usbLocation"].upper() != self.application["usbLocation"].upper():
            raise ValueError("The FM-1 USB location changed")
        if phase == "verification" and route["pnpParent"].upper() != self.application["pnpParent"].upper():
            raise ValueError("The returning FM-1 application parent changed")
        physical = self.usb.collect_port(self.inventory, route["usbLocation"])
        if physical["pnpParent"].upper() != route["pnpParent"].upper():
            raise ValueError("The USB device changed during MIDI inventory")
        return physical

    def pair(self, physical):
        endpoints = self.inventory.collect()
        pair = {}
        for direction, midi in self.ports.items():
            rows = [row for row in endpoints if row["direction"] == direction]
            matches = [row for row in rows if row["usb"] == {
                "pnpParent": physical["pnpParent"], "usbLocation": physical["usbLocation"],
            }]
            actual = midi.get_ports()
            if len(matches) != 1 or actual != self.names(direction, len(rows)):
                raise ValueError("WinMM port names, indices, or USB parents did not resolve uniquely")
            index = matches[0]["winmmIndex"]
            pair[direction] = dict(matches[0], backendName=actual[index])
        return pair

    def snapshot(self, phase, prior):
        if self.opened:
            raise RuntimeError("Close MIDI endpoints before capturing the next route")
        previous_phase = {"application": None, "loader": "application", "verification": "loader"}
        if phase not in previous_phase or self.phase != previous_phase[phase]:
            raise ValueError("Unexpected MIDI update phase")
        if prior != (self.sequence if self.phase is not None else None):
            raise ValueError("Snapshot does not extend the prior USB event sequence")
        deadline = time.monotonic() + 35
        while True:
            events = self.usb.through_now(self.sequence)
            if len(events) > (2 if self.phase else 0):
                raise ValueError("Unexpected extra USB notifications")
            if not self.phase or len(events) == 2:
                try:
                    physical = self.physical_route(phase)
                    pair = self.pair(physical)
                except (ValueError, OSError):
                    if not self.phase:
                        raise
                else:
                    if self.usb.through_now(self.sequence) != events:
                        raise ValueError("USB route changed during MIDI inventory")
                    break
            if time.monotonic() >= deadline:
                raise TimeoutError("Timed out waiting for USB transition and matching MIDI endpoints")
            time.sleep(0.2)
        changes = describe_transition(events, self.current["physical"], physical) if self.phase else []
        if phase == "application":
            self.application = physical
        self.sequence += len(events)
        self.current = {"physical": physical, "pair": pair}
        self.phase = phase
        self.upgrade_sent = False
        endpoint = {
            "phase": phase, "usbLocation": physical["usbLocation"],
            "pnpParent": physical["pnpParent"], "inputParent": physical["pnpParent"],
            "outputParent": physical["pnpParent"],
            "inputId": f"input:{self.sequence}:{pair['input']['winmmIndex']}",
            "outputId": f"output:{self.sequence}:{pair['output']['winmmIndex']}",
        }
        self.current["endpoint"] = endpoint
        return {"sequence": self.sequence, "devices": [endpoint], "events": changes, "completeEventWindow": True}

    def open(self, direction, endpoint_id):
        if direction not in self.ports or direction in self.opened or self.current is None:
            raise ValueError("Unexpected MIDI open")
        if endpoint_id != self.current["endpoint"][direction + "Id"]:
            raise ValueError("MIDI endpoint is outside the admitted route")
        if self.usb.through_now(self.sequence) or self.pair(self.current["physical"]) != self.current["pair"]:
            raise ValueError("MIDI route changed before open")
        port = self.ports[direction]
        port.open_port(self.current["pair"][direction]["winmmIndex"])
        self.opened[direction] = port
        if direction == "input":
            port.ignore_types(sysex=False, timing=True, active_sense=True)
            port.set_callback(lambda message, _: self.emit({"midi": list(message[0])}))
        if self.usb.through_now(self.sequence):
            raise ValueError("USB route changed while opening MIDI")

    def send(self, data):
        if set(self.opened) != {"input", "output"} or self.usb.through_now(self.sequence):
            raise ValueError("MIDI route is no longer admitted")
        if not isinstance(data, list) or not 2 <= len(data) <= 640 or data[0] != 240 or data[-1] != 247 or any(
            type(value) is not int or not 0 <= value <= 127 for value in data[1:-1]
        ):
            raise ValueError("Invalid outbound SysEx")
        if data != HANDSHAKE:
            if not self.allow_upgrade or self.phase not in ("application", "loader"):
                raise ValueError("This worker phase admits only read-only identity queries")
            if not self.upgrade_sent and data == UPGRADE:
                self.upgrade_sent = True
            elif not self.upgrade_sent or len(data) < 17 or data[:4] != [240, 0, 50, 65]:
                raise ValueError("Only an initial upgrade and framed package responses are admitted")
        self.opened["output"].send_message(data)

    def close(self, direction):
        port = self.ports[direction]
        if port.is_port_open():
            if direction == "input":
                port.cancel_callback()
            port.close_port()
        if port.is_port_open():
            raise RuntimeError("WinMM port closure could not be verified")
        self.opened.pop(direction, None)


def main():
    import rtmidi
    if sys.argv[1:] not in (["identity-only"], ["attended-install"]):
        raise SystemExit("Expected identity-only or attended-install mode")
    lock = Lock()

    def emit(record):
        with lock:
            print(json.dumps(record, separators=(",", ":")), flush=True)

    inventory = Inventory()
    ports = {"input": rtmidi.MidiIn(rtmidi.API_WINDOWS_MM), "output": rtmidi.MidiOut(rtmidi.API_WINDOWS_MM)}
    with UsbEvents() as usb:
        worker = MidiWorker(
            inventory, usb, ports, lambda d, n: native_names(inventory.winmm, d, n),
            emit, allow_upgrade=sys.argv[1] == "attended-install",
        )
        commands = {"snapshot": worker.snapshot, "open": worker.open, "send": worker.send, "close": worker.close}
        try:
            for line in sys.stdin:
                request = json.loads(line)
                try:
                    value = commands[request["method"]](*request["args"])
                except Exception as error:
                    emit({"id": request["id"], "error": str(error)})
                else:
                    emit({"id": request["id"], "value": value})
        finally:
            for direction in ("input", "output"):
                worker.close(direction)


if __name__ == "__main__":
    main()
