import asyncio
import unittest
from unittest.mock import patch
from types import SimpleNamespace

from protocol import FRAME, SERVICE
from ble_session import listen, scan


class Client:
    def __init__(self, device, disconnected_callback):
        self.drop = disconnected_callback
        self.services = SimpleNamespace(get_service=lambda uuid: self)

    def get_characteristic(self, uuid):
        return uuid

    async def connect(self):
        self.is_connected = True

    async def disconnect(self):
        self.is_connected = False

    async def start_notify(self, uuid, callback):
        callback(None, FRAME.pack(1, 2, 0, 0, 0, 10))
        for seq in (0, 0, 1):
            callback(None, FRAME.pack(1, 1, 2, 99, seq, 20 + seq))
        self.drop(self)


class ConnectionTest(unittest.IsolatedAsyncioTestCase):
    async def test_repeat(self):
        received = []
        with patch('ble_session.BleakClient', Client):
            await asyncio.wait_for(listen(None, lambda k,v: received.append((k,v))), 1)
        self.assertEqual([v.name for k,v in received if k == 'event'], ['已就绪','左滑','左滑'])

    async def test_initial_timeout(self):
        closed = []

        class Silent(Client):
            async def start_notify(self, uuid, callback):
                callback(None, FRAME.pack(1, 1, 2, 90, 0, 1))

            async def disconnect(self):
                closed.append(True)

        wait_for = asyncio.wait_for
        async def fast_wait(awaitable, seconds):
            return await wait_for(awaitable, .01)

        with patch('ble_session.BleakClient', Silent), patch('ble_session.asyncio.wait_for', fast_wait):
            with self.assertRaises(TimeoutError):
                await listen(None, lambda *_: None)
        self.assertEqual(closed, [True])

    async def test_scan_filter_and_reconnect(self):
        class Scanner:
            def __init__(self, callback, scanning_mode):
                self.callback = callback

            async def __aenter__(self):
                for address, name, services in [
                    ('A', 'BADGE-GESTURE-38FC', [SERVICE]),
                    ('B', 'BADGE-APP-38FC', []),
                    ('C', 'BADGE-APP-38FC', [SERVICE]),
                    ('C', 'BADGE-APP-38FC', [SERVICE]),
                    ('D', 'BADGE-APP-0100', [SERVICE]),
                ]:
                    self.callback(SimpleNamespace(address=address),
                                  SimpleNamespace(local_name=name, service_uuids=services, rssi=-55))
                return self

            async def __aexit__(self, *_):
                pass

        with patch('ble_session.BleakScanner', Scanner), patch('ble_session.asyncio.sleep'):
            self.assertEqual([d.address for _, d in await scan(None)], ['D', 'C'])
            self.assertEqual([d.address for _, d in await scan('C')], ['C'])
            self.assertEqual(await scan('B'), [])
