"""应用固件通知的格式和会话内顺序检查。"""
import re
from dataclasses import dataclass
from struct import Struct

SERVICE = '2a1b9ce0-7b98-4ad7-88fd-6bcd700bcf24'
RESULT = '2a1b9ce1-7b98-4ad7-88fd-6bcd700bcf24'
FRAME = Struct('<BBBBIQ')
GESTURE, STATUS = 1, 2
LABELS = {2: '左滑', 3: '右滑', 4: '双摇'}
STATES = {0: '已就绪', 1: '传感器初始化失败', 2: '传感器读取失败', 3: '模型异常', 4: '准备中'}


def match(name):
    return bool(re.fullmatch(r'BADGE-APP-[0-9A-F]{4}', name or ''))


@dataclass(frozen=True)
class Event:
    kind: int
    code: int
    pct: int
    seq: int
    ms: int
    missing: int = 0

    @property
    def name(self):
        return (LABELS if self.kind == GESTURE else STATES)[self.code]


class Stream:
    def __init__(self):
        self.ready = False
        self.seq = None
        self.ms = -1

    def receive(self, data):
        if not isinstance(data, (bytes, bytearray)) or len(data) != FRAME.size:
            raise ValueError('通知长度异常')
        version, kind, code, pct, seq, ms = FRAME.unpack(data)
        if version != 1 or kind not in (GESTURE, STATUS):
            raise ValueError('协议不匹配')
        missing = 0
        if kind == STATUS:
            if code not in STATES or pct or seq:
                raise ValueError('设备状态无效')
            if ms < self.ms:
                return None
            self.ready = code == 0
        else:
            if code not in LABELS or pct > 100:
                raise ValueError('动作字段无效')
            if not self.ready or ms < self.ms:
                return None
            if self.seq is not None:
                delta = (seq - self.seq) & 0xffffffff
                if not 0 < delta < 0x80000000:
                    return None
                missing = delta - 1
            self.seq = seq
        self.ms = ms
        return Event(kind, code, pct, seq, ms, missing)
