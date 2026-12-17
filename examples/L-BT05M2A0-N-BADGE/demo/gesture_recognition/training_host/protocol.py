"""BADGE 手势采集 BLE 协议编解码。"""

import struct
from dataclasses import dataclass

SERVICE = '2a1b9cd0-7b98-4ad7-88fd-6bcd700bcf24'
INFO = '2a1b9cd1-7b98-4ad7-88fd-6bcd700bcf24'
CONTROL = '2a1b9cd2-7b98-4ad7-88fd-6bcd700bcf24'
STREAM = '2a1b9cd3-7b98-4ad7-88fd-6bcd700bcf24'
PREFIX = 'BADGE-GESTURE-'
VERSION = 1
START, STOP, MARK_BEGIN, MARK_END = range(1, 5)
DATA, ACK, STATUS = range(1, 4)
NO_LABEL = 255
LABELS = ('静止', '其他动作', '左滑', '右滑', '双摇')
ERRORS = {1: '当前状态不允许', 2: '会话或请求号不匹配', 3: '传感器未就绪',
          4: '设备仍在处理命令', 5: '传感器初始化失败', 6: '传感器读取失败'}
MASK = (1 << 32) - 1
HALF = 1 << 31
_INFO = struct.Struct('<BBHHHQI')
_CONTROL = struct.Struct('<BBHIBB')
_DATA = struct.Struct('<BBIIIhhh')
_REPLY = struct.Struct('<BBIHBBIIBB')


@dataclass(frozen=True, slots=True)
class DeviceInfo:
    period_ms: int
    range_mg: int
    odr_hz: int
    device_id: int


@dataclass(frozen=True, slots=True)
class Data:
    session: int
    seq: int
    t_ms: int
    x: int
    y: int
    z: int


@dataclass(frozen=True, slots=True)
class Reply:
    kind: int
    session: int
    request: int
    opcode: int
    code: int
    seq: int
    t_ms: int
    label: int
    state: int


def identify(payload):
    if len(payload) != _INFO.size:
        raise ValueError('INFO 帧长度错误')
    version, axes, period, scale, odr, uid, reserved = _INFO.unpack(payload)
    if (version, axes, period, scale, odr, reserved) != (VERSION, 3, 10, 4000, 125, 0) or not uid:
        raise ValueError('设备协议版本、标识或采样配置不兼容')
    return DeviceInfo(period, scale, odr, uid)


def command(opcode, request, session, label=NO_LABEL):
    if not 1 <= request <= 65535 or not 1 <= session <= MASK:
        raise ValueError('会话号或请求号超出范围')
    if opcode in (START, STOP):
        legal_label = label == NO_LABEL
    else:
        legal_label = opcode in (MARK_BEGIN, MARK_END) and 0 <= label < len(LABELS)
    if not legal_label:
        raise ValueError('命令或标签不合法')
    return _CONTROL.pack(VERSION, opcode, request, session, label, 0)


def decode(payload):
    if len(payload) != _DATA.size or payload[0] != VERSION:
        raise ValueError('通知帧长度或版本错误')
    if payload[1] == DATA:
        sample = Data(*_DATA.unpack(payload)[2:])
        if not sample.session or any(not -4000 <= axis <= 3998 for axis in (sample.x, sample.y, sample.z)):
            raise ValueError('样本字段越界')
        return sample
    if payload[1] in (ACK, STATUS):
        reply = Reply(*_REPLY.unpack(payload)[1:])
        if (not reply.session or reply.state not in (0, 1) or
                reply.label not in (*range(len(LABELS)), NO_LABEL)):
            raise ValueError('应答会话或状态字段不合法')
        if reply.kind == ACK and reply.request and reply.opcode in (START, STOP, MARK_BEGIN, MARK_END) and reply.code <= 4:
            if reply.code and (reply.seq or reply.t_ms):
                raise ValueError('失败应答带有非法边界')
            return reply
        if reply.kind == STATUS and not reply.request and not reply.opcode and reply.code in (0, 5, 6):
            return reply
    raise ValueError('通知类型或应答字段不合法')
