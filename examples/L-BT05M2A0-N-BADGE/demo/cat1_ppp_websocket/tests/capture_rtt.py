"""用已安装SEGGER DLL读取RTT通道0；不烧录，显式--reset时才复位。"""
import argparse
import ctypes as c
from pathlib import Path
import time

p = argparse.ArgumentParser()
p.add_argument('--serial', required=True, type=int)
p.add_argument('--address', required=True, type=lambda x: int(x, 0))
p.add_argument('--seconds', type=int, default=90)
p.add_argument('--output', required=True)
p.add_argument('--reset', action='store_true', help='先启动采集，清空旧日志，再复位运行一次')
p.add_argument('--resume', action='store_true', help='启动采集后放行暂停的CPU')
p.add_argument('--dll', default=r'C:\Program Files\SEGGER\Flasher_V938a\JLink_x64.dll')
a = p.parse_args()
d = c.WinDLL(a.dll)
d.JLINKARM_Open.restype = c.c_char_p
d.JLINKARM_EMU_SelectByUSBSN.argtypes = [c.c_uint]
d.JLINKARM_ExecCommand.argtypes = [c.c_char_p, c.c_void_p, c.c_int]
d.JLINK_RTTERMINAL_Control.argtypes = [c.c_uint, c.c_void_p]
d.JLINK_RTTERMINAL_Read.argtypes = [c.c_uint, c.c_void_p, c.c_uint]
d.JLINKARM_ReadMem.argtypes = [c.c_uint, c.c_uint, c.c_void_p]
error = c.create_string_buffer(512)
started = False
try:
    if d.JLINKARM_EMU_SelectByUSBSN(a.serial) < 0:
        raise RuntimeError('指定探针不可用')
    opened = d.JLINKARM_Open()
    if opened:
        raise RuntimeError(opened.decode(errors='replace'))
    for command in [b'Device=nRF54LM20A_M33', f'SetRTTAddr 0x{a.address:x}'.encode()]:
        if d.JLINKARM_ExecCommand(command, error, len(error)) < 0:
            raise RuntimeError(error.value.decode(errors='replace'))
    if d.JLINKARM_TIF_Select(1) < 0:
        raise RuntimeError('无法选择SWD')
    d.JLINKARM_SetSpeed(4000)
    if d.JLINKARM_Connect() < 0:
        raise RuntimeError('SWD目标连接失败')
    if d.JLINK_RTTERMINAL_Control(0, None) < 0:
        raise RuntimeError('RTT启动失败')
    started = True
    buffer = c.create_string_buffer(8192)
    if a.reset:
        # 无复位烧录/连接可能保留旧RTT内容；先消费，避免启动日志因缓冲已满而被丢弃。
        for _ in range(16):
            if d.JLINK_RTTERMINAL_Read(0, buffer, len(buffer)) <= 0:
                break
        dhcsr = c.c_uint()
        if d.JLINKARM_ReadMem(0xE000EDF0, 4, c.byref(dhcsr)) < 0:
            raise RuntimeError('读取调试状态失败')
        print(f'复位前 DHCSR={dhcsr.value:#010x}', flush=True)
        if d.JLINKARM_Reset() < 0:
            raise RuntimeError('目标复位失败')
    if a.reset or a.resume:
        d.JLINKARM_Go.restype = None
        d.JLINKARM_Go()
    output = Path(a.output)
    output.parent.mkdir(parents=True, exist_ok=True)
    received = bytearray()
    end = time.monotonic() + a.seconds
    with output.open('wb') as stream:
        while time.monotonic() < end:
            count = d.JLINK_RTTERMINAL_Read(0, buffer, len(buffer))
            if count < 0:
                raise RuntimeError(f'RTT读取失败: {count}')
            if count:
                chunk = buffer.raw[:count]
                stream.write(chunk)
                stream.flush()
                received.extend(chunk)
                # 完整UTF-8文本回读，避免跨块字符影响终态判断。
                text = received.decode('utf-8', errors='replace')
                if any(marker in text for marker in (
                    'Session failed:', 'Session stopped by power protection:',
                    'Text sent,', '会话失败:', '固定文本已完整发送',
                )):
                    break
            time.sleep(0.1)
    print(received.decode('utf-8', errors='replace')[-12000:])
    print(f'RTT日志字节数: {len(received)}；保存至: {output}')
    if not received:
        raise RuntimeError('捕获期内未收到RTT日志')
finally:
    if started:
        d.JLINK_RTTERMINAL_Control(1, None)
    d.JLINKARM_Close()
