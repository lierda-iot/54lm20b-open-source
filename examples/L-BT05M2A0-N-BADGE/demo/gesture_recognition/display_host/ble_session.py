"""只订阅应用固件，连接与事件顺序独立于训练工具。"""
import asyncio
import contextlib
import logging

from bleak import BleakClient, BleakScanner
from bleak.exc import BleakBluetoothNotAvailableError

from protocol import RESULT, SERVICE, STATUS, Stream, match


async def scan(address):
    found = {}

    def observe(device, ad):
        if address and device.address != address:
            return
        if match(ad.local_name) and SERVICE in ad.service_uuids:
            if device.address not in found:
                logging.info('匹配广播 %s，信号 %d dBm', ad.local_name, ad.rssi)
            found[device.address] = (ad.local_name, device)

    async with BleakScanner(observe, scanning_mode='active'):
        await asyncio.sleep(10)
    return sorted(found.values(), key=lambda pair: (pair[0], pair[1].address))


async def listen(device, emit):
    stream = Stream()
    first = asyncio.Event()
    dropped = asyncio.Event()
    client = BleakClient(device, disconnected_callback=lambda _: dropped.set())
    active = True

    def notify(_, data):
        if not active or dropped.is_set():
            return
        try:
            event = stream.receive(data)
        except ValueError as error:
            emit('warning', str(error))
            return
        if event:
            if event.kind == STATUS:
                first.set()
            emit('event', event)

    try:
        async with asyncio.timeout(15):
            await client.connect()
            service = client.services.get_service(SERVICE)
            char = service.get_characteristic(RESULT) if service else None
            if not char:
                raise RuntimeError('应用固件服务不匹配')
            emit('state', '已连接，等待设备状态')
            await client.start_notify(char, notify)
        await asyncio.wait_for(first.wait(), 3)
        await dropped.wait()
    finally:
        active = False
        with contextlib.suppress(Exception):
            await asyncio.wait_for(client.disconnect(), 5)


async def monitor(emit, choose):
    address = None
    while True:
        try:
            emit('state', '正在重新扫描' if address else '正在扫描设备')
            matches = await scan(address)
            if not matches:
                emit('state', '未找到应用固件，继续扫描')
                await asyncio.sleep(1)
                continue
            name, device = matches[0] if len(matches) == 1 else await choose(matches)
            address = device.address
            emit('device', name)
            emit('state', '正在连接')
            await listen(device, emit)
            emit('state', '连接已断开，正在重连')
        except BleakBluetoothNotAvailableError:
            emit('state', '蓝牙不可用，请开启后重试')
            return
        except TimeoutError:
            emit('state', '连接或首帧超时，正在重试')
        except Exception as error:
            logging.exception('BLE 连接异常')
            emit('state', '连接失败，正在重试')
            emit('warning', str(error))
        await asyncio.sleep(1)
