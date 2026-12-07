"""GSM modem helpers over ``ct_modem_*``.

Copyright (c) Ji-Feng Tsai. All rights reserved.
Code released under the MIT license.
"""

from __future__ import annotations

import ctypes
from types import TracebackType

from typing import Optional, Type

from . import _lib
from .errors import CometTextelError, Status
from .pdu import DCS_UCS2, Message, StatusReport, _as_utf8, _c_z, _check, message_from_ct

MODEM_PROFILE_GENERIC = 0
MODEM_PROFILE_SIMCOM = 1
MODEM_PROFILE_QUECTEL = 2
MODEM_PROFILE_AUTO = 3

INBOUND_MESSAGE_STORED = 0
INBOUND_STATUS_REPORT_STORED = 1

class InboundIndication:
    """Parsed ``+CMTI`` / ``+CDSI`` storage indication."""

    __slots__ = ("kind", "index", "memory")

    def __init__(self, kind: int, index: int, memory: str) -> None:
        self.kind = int(kind)
        self.index = int(index)
        self.memory = memory


class GsmModem:
    """Context-managed wrapper around an opaque ``ct_modem`` handle."""

    def __init__(self) -> None:
        """Create a new modem object."""
        
        lib = _lib.load()
        handle = lib.ct_modem_create()
        if not handle:
            raise CometTextelError(100, "ct_modem_create", "null handle")
        self._handle = handle
        self._closed = False

    def close(self) -> None:
        """Destroy the native modem (idempotent)."""

        if self._closed:
            return
        lib = _lib.load()
        lib.ct_modem_destroy(self._handle)
        self._handle = None
        self._closed = True

    def __enter__(self) -> GsmModem:
        """Return the modem when the context is entered."""

        return self

    def __exit__(
        self,
        exc_type: Optional[Type[BaseException]],
        exc: Optional[BaseException],
        tb: Optional[TracebackType],
    ) -> None:
        """Close the modem when the context is exited."""

        self.close()

    def __del__(self) -> None:
        """Destroy the modem when the object is garbage collected."""

        try:
            self.close()
        except Exception:
            pass

    def _ensure_open(self) -> ctypes.CDLL:
        """Ensure the modem is open."""

        if self._closed or not self._handle:
            raise CometTextelError(2, "GsmModem", "modem is closed")
        return _lib.load()

    def set_modem_profile(self, profile: int) -> None:
        """Select a vendor profile before :meth:`open`. Requires C ABI v4."""

        lib = self._ensure_open()
        setter = getattr(lib, "ct_modem_set_profile", None)
        if not callable(setter):
            raise CometTextelError(
                9,
                "ct_modem_set_profile",
                f"native C ABI version {_lib.api_version()} does not provide modem profiles",
            )
        status = setter(self._handle, int(profile))
        _check(status, "ct_modem_set_profile")

    def modem_profile(self) -> int:
        """Return the profile id set on this handle (requires C ABI v4)."""

        lib = self._ensure_open()
        getter = getattr(lib, "ct_modem_get_profile", None)
        if not callable(getter):
            raise CometTextelError(
                9,
                "ct_modem_get_profile",
                f"native C ABI version {_lib.api_version()} does not provide modem profiles",
            )
        value = ctypes.c_int()
        status = getter(self._handle, ctypes.byref(value))
        _check(status, "ct_modem_get_profile")
        return int(value.value)

    def resolved_modem_profile(self) -> int:
        """Return the profile applied by the last successful :meth:`open`."""

        lib = self._ensure_open()
        getter = getattr(lib, "ct_modem_get_resolved_profile", None)
        if not callable(getter):
            raise CometTextelError(
                9,
                "ct_modem_get_resolved_profile",
                f"native C ABI version {_lib.api_version()} does not provide modem profiles",
            )
        value = ctypes.c_int()
        status = getter(self._handle, ctypes.byref(value))
        _check(status, "ct_modem_get_resolved_profile")
        return int(value.value)

    def modem_identity(self) -> tuple[str, str]:
        """Return (manufacturer, model) from auto-detect after :meth:`open`."""

        lib = self._ensure_open()
        identity = getattr(lib, "ct_modem_get_identity", None)
        if not callable(identity):
            raise CometTextelError(
                9,
                "ct_modem_get_identity",
                f"native C ABI version {_lib.api_version()} does not provide modem profiles",
            )
        mfg = ctypes.create_string_buffer(64)
        model = ctypes.create_string_buffer(64)
        status = identity(self._handle, mfg, len(mfg), model, len(model))
        _check(status, "ct_modem_get_identity")
        return mfg.value.decode("utf-8", errors="replace"), model.value.decode(
            "utf-8", errors="replace"
        )

    def open(self, port: str, baud_rate: int = 115200) -> None:
        """Open the serial port and initialize PDU mode."""

        if not port:
            raise ValueError("port must be non-empty")
        lib = self._ensure_open()
        status = lib.ct_modem_open(self._handle, _as_utf8(port), int(baud_rate))
        _check(status, "ct_modem_open")

    def send(
        self,
        destination: str,
        text: str,
        smsc: str = "",
        dcs: int = DCS_UCS2,
        timeout_ms: int = 10000,
        *,
        relative_validity_period: Optional[int] = None,
        request_status_report: bool = False,
    ) -> None:
        """Send an SMS with optional relative TP-VP and TP-SRR."""

        if not destination:
            raise ValueError("destination must be non-empty")
        lib = self._ensure_open()
        vp = -1 if relative_validity_period is None else int(relative_validity_period)
        status = lib.ct_modem_send_ex(
            self._handle,
            _as_utf8(smsc),
            _as_utf8(destination),
            _as_utf8(text),
            int(dcs),
            vp,
            int(bool(request_status_report)),
            int(timeout_ms),
        )
        _check(status, "ct_modem_send")

    def list(self, max_count: int = 64, timeout_ms: int = 8000) -> list[Message]:
        """List stored messages (complete concat sets are rejoined)."""

        if max_count <= 0:
            raise ValueError("max_count must be positive")
        lib = self._ensure_open()
        buffer = (_lib.CtMessage * max_count)()
        count = ctypes.c_int(0)
        status = lib.ct_modem_list(
            self._handle,
            buffer,
            int(max_count),
            ctypes.byref(count),
            int(timeout_ms),
        )
        _check(status, "ct_modem_list")
        n = int(count.value)
        return [message_from_ct(buffer[i]) for i in range(n)]

    def delete(self, index: int, timeout_ms: int = 5000) -> None:
        """Delete one stored message by modem storage index."""

        lib = self._ensure_open()
        status = lib.ct_modem_delete(self._handle, int(index), int(timeout_ms))
        _check(status, "ct_modem_delete")

    def run_at_command(self, command: str, timeout_ms: int = 3000, *, response_cap: int = 4096) -> str:
        """Send one AT command and return accumulated modem text on OK.

        Raises ``CometTextelError`` with ``Status.UNSUPPORTED`` when the native
        library is older than C ABI v3.
        """

        if not command:
            raise ValueError("command must be non-empty")
        if response_cap <= 0:
            raise ValueError("response_cap must be positive")

        lib = self._ensure_open()
        run_at = getattr(lib, "ct_modem_run_at_command", None)
        if not callable(run_at):
            raise CometTextelError(
                Status.UNSUPPORTED,
                "ct_modem_run_at_command",
                f"native C ABI version {_lib.api_version()} does not provide "
                "generic AT command execution",
            )

        buffer = ctypes.create_string_buffer(int(response_cap))
        status = run_at(
            self._handle,
            _as_utf8(command),
            buffer,
            int(response_cap),
            int(timeout_ms),
        )
        response = buffer.value.decode("utf-8", errors="replace")
        _check(status, "ct_modem_run_at_command")
        return response

    def poll_status_report(self, timeout_ms: int = 0) -> StatusReport:
        """Drain URC input and return one SMS-STATUS-REPORT if available.

        ``timeout_ms=0`` is non-blocking after a single drain. Raises
        ``CometTextelError`` with ``Status.TIMEOUT`` when none is queued, or
        ``Status.UNSUPPORTED`` when the native library is older than C ABI v3.
        """

        lib = self._ensure_open()
        poll = getattr(lib, "ct_modem_poll_status_report", None)
        if not callable(poll):
            raise CometTextelError(
                Status.UNSUPPORTED,
                "ct_modem_poll_status_report",
                f"native C ABI version {_lib.api_version()} does not provide "
                "modem Status Report polling",
            )

        out = _lib.CtStatusReport()
        status = poll(self._handle, ctypes.byref(out), int(timeout_ms))
        _check(status, "ct_modem_poll_status_report")
        return StatusReport(
            message_reference=int(out.message_reference),
            tp_status=int(out.tp_status),
            recipient_address=_c_z(out.recipient_address),
            service_timestamp=_c_z(out.service_timestamp),
            discharge_time=_c_z(out.discharge_time),
        )

    def poll_inbound_indication(self, timeout_ms: int = 0) -> InboundIndication:
        """Drain URC input and return one ``+CMTI`` / ``+CDSI`` if available.

        ``timeout_ms=0`` is non-blocking after a single drain. Raises
        ``CometTextelError`` with ``Status.TIMEOUT`` when none is queued, or
        ``Status.UNSUPPORTED`` when the native library is older than C ABI v5.
        """

        lib = self._ensure_open()
        poll = getattr(lib, "ct_modem_poll_inbound_indication", None)
        if not callable(poll):
            raise CometTextelError(
                Status.UNSUPPORTED,
                "ct_modem_poll_inbound_indication",
                f"native C ABI version {_lib.api_version()} does not provide "
                "inbound indication polling",
            )

        out = _lib.CtInboundIndication()
        status = poll(self._handle, ctypes.byref(out), int(timeout_ms))
        _check(status, "ct_modem_poll_inbound_indication")
        return InboundIndication(
            kind=int(out.kind),
            index=int(out.index),
            memory=_c_z(out.memory),
        )

    def poll_mt_message(self, timeout_ms: int = 0) -> Message:
        """Drain URC input and return one ``+CMT`` message if available.

        ``timeout_ms=0`` is non-blocking after a single drain. Raises
        ``CometTextelError`` with ``Status.TIMEOUT`` when none is queued, or
        ``Status.UNSUPPORTED`` when the native library is older than C ABI v5.
        """

        lib = self._ensure_open()
        poll = getattr(lib, "ct_modem_poll_mt_message", None)
        if not callable(poll):
            raise CometTextelError(
                Status.UNSUPPORTED,
                "ct_modem_poll_mt_message",
                f"native C ABI version {_lib.api_version()} does not provide "
                "direct +CMT message polling",
            )

        out = _lib.CtMessage()
        status = poll(self._handle, ctypes.byref(out), int(timeout_ms))
        _check(status, "ct_modem_poll_mt_message")
        return message_from_ct(out)
