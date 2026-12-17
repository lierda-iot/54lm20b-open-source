"""用 Windows BLE 连接 BADGE，并将设备采样与标注应答关联。"""

import asyncio
from dataclasses import dataclass
import re
import secrets
import time

from bleak import BleakClient, BleakScanner
from bleak.exc import BleakBluetoothNotAvailableError

from protocol import (ACK, CONTROL, ERRORS, INFO, MARK_BEGIN, MARK_END, NO_LABEL,
                      PREFIX, SERVICE, START, STATUS, STOP, STREAM, Data, command,
                      decode, identify)
from recording import Recording

_NAME = re.compile(re.escape(PREFIX) + '[0-9A-F]{4}')


@dataclass(frozen=True, slots=True)
class Candidate:
    device: object
    name: str


async def scan(timeout=10):
    matches = {}

    def observe(device, advertisement):
        name = advertisement.local_name or ''
        if _NAME.fullmatch(name) and SERVICE in advertisement.service_uuids:
            matches[device.address] = Candidate(device, name)

    try:
        async with BleakScanner(observe, scanning_mode='active'):
            await asyncio.sleep(timeout)
    except BleakBluetoothNotAvailableError as exc:
        raise RuntimeError('蓝牙不可用，请在 Windows 中开启蓝牙并检查内置适配器') from exc
    return sorted(matches.values(), key=lambda item: (item.name, item.device.address))


class Session:
    def __init__(self, candidate, root, purpose):
        self.candidate = candidate
        self.root = root
        self.purpose = purpose
        self.id = secrets.randbelow((1 << 32) - 1) + 1
        self.client = BleakClient(candidate.device, disconnected_callback=self._disconnected)
        self.first_sample = asyncio.Event()
        self.disconnected = asyncio.Event()
        self.recorder = None
        self.active_label = NO_LABEL
        self.notice = ''
        self._next_request = 1
        self._pending = None
        self._closing = False

    def _disconnected(self, _client):
        self.disconnected.set()
        if self._pending is not None:
            _, _, _, future = self._pending
            if not future.done():
                future.set_exception(ConnectionError('设备已断开'))
        if self.recorder is not None and not self._closing:
            self.recorder.close('disconnect')
        self.active_label = NO_LABEL

    def _notice(self, _characteristic, payload):
        if self.recorder is None or self.disconnected.is_set():
            return
        try:
            frame = decode(payload)
        except ValueError as exc:
            self.recorder.note_invalid()
            self.notice = str(exc)
            return
        if frame.session != self.id:
            return
        if isinstance(frame, Data):
            self.recorder.sample(frame)
            if self.recorder.received:
                self.first_sample.set()
            return
        if frame.kind == STATUS:
            self.recorder.reply(frame)
            self.active_label = frame.label
            self.notice = ERRORS.get(frame.code, '传感器数据已恢复')
            return
        if frame.kind == ACK and self._pending is not None:
            request, opcode, click_ns, future = self._pending
            if frame.request == request and frame.opcode == opcode and not future.done():
                self.recorder.reply(frame, click_ns)
                self.active_label = frame.label
                future.set_result(frame)

    async def _request(self, op, label=NO_LABEL, click_ns=None):
        if self._pending is not None:
            raise RuntimeError('仍在等待上一条设备应答')
        request = self._next_request
        payload = command(op, request, self.id, label)
        self._next_request += 1
        future = asyncio.get_running_loop().create_future()
        self._pending = (request, op, click_ns, future)
        try:
            async with asyncio.timeout(2):
                await self.client.write_gatt_char(CONTROL, payload, response=True)
                result = await future
        finally:
            self._pending = None
            if not future.done():
                future.cancel()
            elif not future.cancelled():
                future.exception()
        if result.code:
            raise ValueError(ERRORS[result.code])
        return result

    async def start(self):
        try:
            async with asyncio.timeout(15):
                await self.client.connect()
                service = self.client.services.get_service(SERVICE)
                properties = {item.uuid: set(item.properties) for item in service.characteristics} if service else {}
                if any(prop not in properties.get(uuid, ()) for uuid, prop in
                       ((INFO, 'read'), (CONTROL, 'write'), (STREAM, 'notify'))):
                    raise ValueError('设备采集服务或特征不兼容')
                info = identify(await self.client.read_gatt_char(INFO))
                if self.candidate.name != f'{PREFIX}{info.device_id & 0xffff:04X}':
                    raise ValueError('设备广播名称与完整设备标识不匹配')
                self.recorder = Recording(self.root, info, self.id, self.purpose)
                await self.client.start_notify(STREAM, self._notice)
                await self._request(START)
                await asyncio.wait_for(self.first_sample.wait(), timeout=3)
            return self.recorder
        except TimeoutError as exc:
            await self.close('start_timeout')
            raise TimeoutError('连接、设备应答或首条样本超时') from exc
        except (Exception, asyncio.CancelledError):
            await self.close('start_failed')
            raise

    async def mark(self, label, click_ns=None):
        if not self.first_sample.is_set() or self.disconnected.is_set():
            raise ValueError('等待设备有效样本')
        if self.active_label not in (label, NO_LABEL):
            raise ValueError('请先结束当前标注')
        opcode = MARK_END if self.active_label == label else MARK_BEGIN
        return await self._request(opcode, label, click_ns or time.monotonic_ns())

    async def stop(self):
        confirmed = False
        try:
            if self.client.is_connected and self.first_sample.is_set():
                await self._request(STOP)
                confirmed = True
        finally:
            await self.close('stop' if confirmed else 'stop_unconfirmed')

    async def close(self, reason='closed'):
        self._closing = True
        try:
            if self.client.is_connected:
                async with asyncio.timeout(5):
                    await self.client.disconnect()
        finally:
            self.disconnected.set()
            if self.recorder is not None:
                self.recorder.close(reason)
