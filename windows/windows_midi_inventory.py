"""Read-only WinMM / Configuration Manager inventory. Never opens a MIDI port."""

import ctypes as C
from ctypes import wintypes as W
import json
import re
from uuid import UUID


class PropertyKey(C.Structure):
    _fields_ = [("guid", C.c_ubyte * 16), ("pid", W.DWORD)]


class InterfaceData(C.Structure):
    _fields_ = [("size", W.DWORD), ("guid", C.c_ubyte * 16), ("flags", W.DWORD), ("reserved", C.c_size_t)]


class DeviceData(C.Structure):
    _fields_ = [("size", W.DWORD), ("guid", C.c_ubyte * 16), ("node", W.DWORD), ("reserved", C.c_size_t)]


def _key(guid, pid):
    return PropertyKey((C.c_ubyte * 16).from_buffer_copy(UUID(guid).bytes_le), pid)


INSTANCE = _key("78c34fc8-104a-4aca-9e4d-524d52996e57", 256)
LOCATIONS = _key("a45c254e-df1c-4efd-8020-67d146a850e0", 37)
QUERY_INTERFACE = 0x080C
QUERY_INTERFACE_SIZE = 0x080D
PHYSICAL_USB = re.compile(r"USB\\VID_[0-9A-F]{4}&PID_[0-9A-F]{4}\\[^\\]+", re.I)


def _function(library, name, result, *args):
    function = getattr(library, name)
    function.restype = result
    function.argtypes = args
    return function


def _interface(message, index):
    size = W.DWORD()
    status = message(index, QUERY_INTERFACE_SIZE, C.addressof(size), 0)
    if status or not 2 <= size.value <= 32768 or size.value % 2:
        return None
    buffer = C.create_string_buffer(size.value)
    if message(index, QUERY_INTERFACE, C.addressof(buffer), size.value):
        return None
    text = buffer.raw.decode("utf-16-le").split(chr(0), 1)
    return text[0] if len(text) == 2 and text[0] else None


def _property(function, subject, key, expected_type):
    kind = W.DWORD()
    size = W.DWORD()
    status = function(subject, C.byref(key), C.byref(kind), None, C.byref(size), 0)
    if status != 0x1A or not 2 <= size.value <= 32768 or size.value % 2:
        return ()
    buffer = C.create_string_buffer(size.value)
    capacity = size.value
    if function(subject, C.byref(key), C.byref(kind), buffer, C.byref(size), 0):
        return ()
    if kind.value != expected_type or not 2 <= size.value <= capacity or size.value % 2:
        return ()
    text = buffer.raw[:size.value].decode("utf-16-le")
    if not text.endswith(chr(0)):
        return ()
    return tuple(part for part in text.split(chr(0)) if part)


def _setupapi_node(interface):
    setup = C.WinDLL("setupapi", use_last_error=True)
    create = _function(setup, "SetupDiCreateDeviceInfoList", W.HANDLE, C.c_void_p, W.HWND)
    destroy = _function(setup, "SetupDiDestroyDeviceInfoList", W.BOOL, W.HANDLE)
    open_interface = _function(
        setup, "SetupDiOpenDeviceInterfaceW", W.BOOL, W.HANDLE, W.LPCWSTR, W.DWORD,
        C.POINTER(InterfaceData),
    )
    detail = _function(
        setup, "SetupDiGetDeviceInterfaceDetailW", W.BOOL, W.HANDLE, C.POINTER(InterfaceData),
        C.c_void_p, W.DWORD, C.POINTER(W.DWORD), C.POINTER(DeviceData),
    )
    handle = create(None, None)
    if handle == C.c_void_p(-1).value:
        return None
    try:
        data = InterfaceData(size=C.sizeof(InterfaceData))
        node = DeviceData(size=C.sizeof(DeviceData))
        if not open_interface(handle, interface, 0, C.byref(data)):
            return None
        required = W.DWORD()
        detail(handle, C.byref(data), None, 0, C.byref(required), C.byref(node))
        if C.get_last_error() != 122 or not node.node:
            return None
        return node.node
    finally:
        destroy(handle)


class Inventory:
    def __init__(self, winmm=None, cfgmgr=None, setupapi_node=_setupapi_node):
        winmm = C.WinDLL("winmm") if winmm is None else winmm
        cfgmgr = C.WinDLL("cfgmgr32") if cfgmgr is None else cfgmgr
        self.winmm = winmm
        self.setupapi_node = setupapi_node
        property_args = (C.POINTER(PropertyKey), C.POINTER(W.DWORD), C.c_void_p, C.POINTER(W.DWORD), W.ULONG)
        self.interface_property = _function(
            cfgmgr, "CM_Get_Device_Interface_PropertyW", W.DWORD, W.LPCWSTR, *property_args,
        )
        self.node_property = _function(cfgmgr, "CM_Get_DevNode_PropertyW", W.DWORD, W.DWORD, *property_args)
        self.locate = _function(cfgmgr, "CM_Locate_DevNodeW", W.DWORD, C.POINTER(W.DWORD), W.LPCWSTR, W.ULONG)
        self.parent = _function(cfgmgr, "CM_Get_Parent", W.DWORD, C.POINTER(W.DWORD), W.DWORD, W.ULONG)
        self.instance_id = _function(cfgmgr, "CM_Get_Device_IDW", W.DWORD, W.DWORD, W.LPWSTR, W.ULONG, W.ULONG)

    def usb_parent(self, interface):
        instances = _property(self.interface_property, interface, INSTANCE, 0x12)
        node = W.DWORD()
        if len(instances) == 1:
            if self.locate(C.byref(node), instances[0], 0):
                return None
        elif not instances:
            node.value = self.setupapi_node(interface) or 0
        if not node.value:
            return None
        seen = set()
        while node.value not in seen and len(seen) < 16:
            seen.add(node.value)
            buffer = C.create_unicode_buffer(256)
            if self.instance_id(node.value, buffer, len(buffer), 0):
                return None
            if PHYSICAL_USB.fullmatch(buffer.value):
                locations = _property(self.node_property, node.value, LOCATIONS, 0x2012)
                usb = tuple(dict.fromkeys(s.upper() for s in locations if "USBROOT(" in s.upper() and "#USB(" in s.upper()))
                if len(usb) == 1:
                    return {"pnpParent": buffer.value.upper(), "usbLocation": usb[0]}
                return None
            if self.parent(C.byref(node), node.value, 0):
                return None
        return None

    def collect(self):
        result = []
        for label, api in (("input", "midiIn"), ("output", "midiOut")):
            count = _function(self.winmm, api + "GetNumDevs", W.UINT)
            message = _function(self.winmm, api + "Message", W.UINT, C.c_void_p, W.UINT, C.c_size_t, C.c_size_t)
            for index in range(count()):
                interface = _interface(message, index)
                result.append({
                    "direction": label, "winmmIndex": index,
                    "interface": interface, "usb": self.usb_parent(interface) if interface else None,
                })
        return result


if __name__ == "__main__":
    endpoints = Inventory().collect()
    print(json.dumps({
        "inputSlots": sum(row["direction"] == "input" for row in endpoints),
        "outputSlots": sum(row["direction"] == "output" for row in endpoints),
        "resolvedUSBParents": sum(row["usb"] is not None for row in endpoints),
        "portsOpened": 0,
    }))
