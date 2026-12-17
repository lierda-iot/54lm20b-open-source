"""验证独立展示端的事件流。"""
import unittest
from protocol import FRAME, Stream, match


class StreamTests(unittest.TestCase):
    def test_order(self):
        s = Stream()
        event = lambda seq, ms: FRAME.pack(1, 1, 2, 92, seq, ms)
        self.assertIsNone(s.receive(event(1, 10)))
        s.receive(FRAME.pack(1, 2, 0, 0, 0, 10))
        self.assertEqual(s.receive(event(0xffffffff, 11)).name, '左滑')
        self.assertEqual(s.receive(event(0, 12)).name, '左滑')
        for packet in [event(0, 12), event(1, 11), event(0xffffffff, 13), event(0x80000000, 14)]:
            self.assertIsNone(s.receive(packet))
        self.assertEqual(s.receive(event(3, 15)).missing, 2)
        s.receive(FRAME.pack(1, 2, 3, 0, 0, 16))
        self.assertIsNone(s.receive(event(4, 17)))

    def test_format(self):
        s = Stream()
        for data in [b'', bytes(15), bytes(17), bytes(16), FRAME.pack(1,1,1,10,0,1),
                     FRAME.pack(1,1,5,50,0,1), FRAME.pack(1,1,3,101,0,0),
                     FRAME.pack(1,2,0,1,0,1), FRAME.pack(1,2,1,0,1,1)]:
            with self.assertRaises(ValueError):
                s.receive(data)
        for code in [4,1,2,3,0]:
            self.assertEqual(s.receive(FRAME.pack(1,2,code,0,0,10)).code, code)
        self.assertEqual(s.receive(FRAME.pack(1,1,3,0,1,12)).name, '右滑')
        self.assertEqual(s.receive(FRAME.pack(1,1,4,100,2,13)).name, '双摇')
        self.assertTrue(match('BADGE-APP-38FC'))
        for name in ['BADGE-GESTURE-38FC','BADGE-APP-38fc','BADGE-APP-FFF','BADGE-APP-FFFFF',None]:
            self.assertFalse(match(name))
