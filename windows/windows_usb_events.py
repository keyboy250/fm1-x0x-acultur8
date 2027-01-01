"""Passive USB Plug and Play notification capture, with no device opens."""

import ctypes as C
from ctypes import wintypes as W
import json
from threading import Lock
from time import sleep
from uuid import UUID

from windows_midi_inventory import Inventory, _function


USB_DEVICE_CLASS = UUID("a5dcbf10-6530-11d2-901f-00c04fb951ed").bytes_le
CALLBACK = C.WINFUNCTYPE(W.DWORD, W.HANDLE, C.c_void_p, W.DWORD, C.c_void_p, W.DWORD)


class FilterValue(C.Union):
    _fields_ = [("guid", C.c_ubyte * 16), ("handle", W.HANDLE), ("instance", W.WCHAR * 200)]


class NotifyFilter(C.Structure):
    _fields_ = [
        ("size", W.DWORD), ("flags", W.DWORD), ("kind", W.DWORD),
        ("reserved", W.DWORD), ("value", FilterValue),
    ]


def decode_event(action, data):
    if (
        action not in (0, 1) or len(data) < 26 or len(data) % 2
        or data[:8] != bytes(8) or data[8:24] != USB_DEVICE_CLASS
    ):
        raise ValueError("Unexpected USB interface notification")
    path, separator, rest = data[24:].decode("utf-16-le").partition(chr(0))
    if not path or not separator or rest.strip(chr(0)):
        raise ValueError("Invalid USB interface name")
    return {"kind": ("arrived", "removed")[action], "interface": path}


class UsbEvents:
    def __init__(self, cfgmgr=None):
        lib = C.WinDLL("cfgmgr32") if cfgmgr is None else cfgmgr
        self.register = _function(
            lib, "CM_Register_Notification", W.DWORD, C.POINTER(NotifyFilter),
            C.c_void_p, CALLBACK, C.POINTER(W.HANDLE),
        )
        self.unregister = _function(lib, "CM_Unregister_Notification", W.DWORD, W.HANDLE)
        self.list_size = _function(
            lib, "CM_Get_Device_Interface_List_SizeW", W.DWORD,
            C.POINTER(W.ULONG), C.c_void_p, W.LPCWSTR, W.ULONG,
        )
        self.list_interfaces = _function(
            lib, "CM_Get_Device_Interface_ListW", W.DWORD,
            C.c_void_p, W.LPCWSTR, W.LPWSTR, W.ULONG, W.ULONG,
        )
        self._handle = W.HANDLE()
        self._lock = Lock()
        self._events = []
        self._fault = False
        self._callback = CALLBACK(self._on_event)

    def _on_event(self, handle, context, action, data, size):
        with self._lock:
            try:
                if not data or not 26 <= size <= 32768 or len(self._events) >= 4096:
                    raise ValueError("USB notification buffer exceeded")
                event = decode_event(action, C.string_at(data, size))
                self._events.append(dict(event, sequence=len(self._events) + 1))
            except (ValueError, UnicodeError):
                self._fault = True
        return 0

    def __enter__(self):
        if self._handle.value:
            raise RuntimeError("USB event collector is already registered")
        spec = NotifyFilter(size=C.sizeof(NotifyFilter))
        spec.value.guid[:] = USB_DEVICE_CLASS
        status = self.register(C.byref(spec), None, self._callback, C.byref(self._handle))
        if status or not self._handle.value:
            raise OSError(f"Windows USB notification registration failed ({status:#x})")
        return self

    def __exit__(self, *_):
        status = self.unregister(self._handle)
        if status:
            raise OSError(f"Windows USB notification cleanup failed ({status:#x})")
        self._handle = W.HANDLE()

    def through_now(self, after=0):
        with self._lock:
            if self._fault or type(after) is not int or not 0 <= after <= len(self._events):
                raise RuntimeError("USB notification history is incomplete")
            return tuple(event.copy() for event in self._events[after:])

    def collect_port(self, inventory, location):
        """Find the USB_DEVICE interface at the approved port by Windows location."""
        before = len(self.through_now())
        guid = (C.c_ubyte * 16).from_buffer_copy(USB_DEVICE_CLASS)
        size = W.ULONG()
        if self.list_size(C.byref(size), C.byref(guid), None, 0) or not 1 <= size.value <= 65536:
            raise OSError("Windows USB interface list size could not be confirmed")
        buffer = C.create_unicode_buffer(size.value)
        if self.list_interfaces(C.byref(guid), None, buffer, size.value, 0):
            raise OSError("Windows USB interface list could not be collected")
        matches = []
        for interface in filter(None, buffer[:].split(chr(0))):
            identity = inventory.usb_parent(interface)
            if identity and identity["usbLocation"].upper() == location.upper():
                matches.append(dict(identity, interface=interface))
        if self.through_now(before):
            raise RuntimeError("USB inventory changed during the snapshot")
        if len(matches) != 1:
            raise ValueError(f"Expected one USB interface at the approved port, found {len(matches)}")
        return matches[0]


def describe_transition(events, before, after):
    """Bind the raw USB interface removal and arrival to independently resolved parents."""
    location = before["usbLocation"].upper()
    if location != after["usbLocation"].upper() or len(events) != 2:
        raise ValueError("Expected exactly one removal and arrival on the approved USB port")
    result = []
    for event, observation, kind in zip(events, (before, after), ("removed", "arrived")):
        if event["kind"] != kind or event["interface"].upper() != observation["interface"].upper():
            raise ValueError("Windows event does not match the inventoried USB interface")
        result.append(dict(
            kind=kind, parent=observation["pnpParent"], location=location, sequence=event["sequence"],
        ))
    if result[0]["sequence"] >= result[1]["sequence"]:
        raise ValueError("USB events arrived out of order")
    return result


if __name__ == "__main__":
    import sys

    with UsbEvents() as collector:
        native_inventory = Inventory()
        inventory = native_inventory.collect()
        port_check = None
        if len(sys.argv) == 2:
            try:
                selected = collector.collect_port(native_inventory, sys.argv[1])
                port_check = {
                    "oneUsbInterface": True,
                    "sameParentMidiSlots": sum(
                        row["usb"] is not None and row["usb"]["pnpParent"] == selected["pnpParent"]
                        for row in inventory
                    ),
                }
            except ValueError as error:
                port_check = {"oneUsbInterface": False, "detail": str(error)}
        sleep(1)
        events = collector.through_now()
    print(json.dumps(dict(
        nativeRegistrationAndCleanup=True, usbEvents=len(events), midiSlots=len(inventory),
        resolvedUsbMidiSlots=sum(row["usb"] is not None for row in inventory), midiPortsOpened=0,
        approvedPort=port_check,
    )))
