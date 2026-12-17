"""BADGE 手势训练数据采集上位机。"""

import argparse
import asyncio
from pathlib import Path
from queue import Empty, SimpleQueue
from threading import Thread
import time
import tkinter as tk
from tkinter import filedialog, messagebox, simpledialog, ttk

from ble_session import Session, scan
from protocol import LABELS, NO_LABEL
from recording import export


class CaptureApp:
    def __init__(self, ui, root):
        self.ui = ui
        self.loop = asyncio.new_event_loop()
        self.events = SimpleQueue()
        self.worker = Thread(target=self.loop.run_forever, daemon=True)
        self.worker.start()
        self.session = None
        self.task = None
        self.watcher = None
        self.busy = False
        self.state = 'idle'
        self.active = NO_LABEL
        self.root = tk.StringVar(value=str(root))
        self.purpose = tk.StringVar(value='训练')
        self.status = tk.StringVar(value='等待开始')
        self.metrics = tk.StringVar(value='有效 0 · 缺号 0 · 拒收 0')

        ui.title('BADGE 手势训练采集')
        ui.minsize(680, 320)
        panel = ttk.Frame(ui, padding=18)
        panel.pack(fill='both', expand=True)
        panel.columnconfigure(1, weight=1)
        ttk.Label(panel, text='保存目录').grid(row=0, column=0, sticky='w', padx=(0, 10))
        self.root_entry = ttk.Entry(panel, textvariable=self.root)
        self.root_entry.grid(row=0, column=1, sticky='ew')
        self.browse_button = ttk.Button(panel, text='浏览', command=self.browse)
        self.browse_button.grid(row=0, column=2, padx=(8, 0))
        ttk.Label(panel, text='会话用途').grid(row=1, column=0, sticky='w', pady=12)
        self.purpose_box = ttk.Combobox(panel, textvariable=self.purpose, values=('训练', '验证'),
                                        state='readonly', width=8)
        self.purpose_box.grid(row=1, column=1, sticky='w')

        actions = ttk.Frame(panel)
        actions.grid(row=2, column=0, columnspan=3, sticky='w')
        self.start_button = ttk.Button(actions, text='开始测试', command=self.start)
        self.start_button.pack(side='left', padx=(0, 8))
        self.stop_button = ttk.Button(actions, text='停止', command=self.stop)
        self.stop_button.pack(side='left', padx=(0, 8))
        self.export_button = ttk.Button(actions, text='导出训练 CSV', command=self.export)
        self.export_button.pack(side='left')
        ttk.Label(panel, textvariable=self.status, wraplength=630).grid(
            row=3, column=0, columnspan=3, sticky='w', pady=(16, 3))
        ttk.Label(panel, textvariable=self.metrics).grid(row=4, column=0, columnspan=3, sticky='w')

        markers = ttk.LabelFrame(panel, text='动作标注', padding=10)
        markers.grid(row=5, column=0, columnspan=3, sticky='ew', pady=(16, 0))
        self.buttons = {}
        for label in (2, 3, 4, 0, 1):
            button = ttk.Button(markers, text=LABELS[label], command=lambda value=label: self.mark(value))
            self.buttons[label] = button
            button.pack(side='left', padx=(0, 6))

        ui.protocol('WM_DELETE_WINDOW', self.close)
        self.refresh()
        ui.after(80, self.poll)

    def refresh(self):
        idle = self.state == 'idle' and not self.busy
        recording = self.state == 'recording' and not self.busy
        for widget in (self.start_button, self.export_button, self.browse_button, self.root_entry):
            widget.configure(state='normal' if idle else 'disabled')
        self.purpose_box.configure(state='readonly' if idle else 'disabled')
        self.stop_button.configure(state='normal' if recording else 'disabled')
        for label, button in self.buttons.items():
            button.configure(text=f'结束{LABELS[label]}' if self.active == label else LABELS[label],
                             state='normal' if recording and self.active in (NO_LABEL, label) else 'disabled')

    def submit(self, name, coroutine):
        async def launch():
            self.task = asyncio.current_task()
            try:
                result = await coroutine
            except Exception as exc:
                self.events.put((name, None, str(exc) or type(exc).__name__))
            else:
                self.events.put((name, result, None))
            finally:
                self.task = None

        self.busy = True
        self.refresh()
        asyncio.run_coroutine_threadsafe(launch(), self.loop)

    def browse(self):
        directory = filedialog.askdirectory(parent=self.ui, initialdir=self.root.get())
        if directory:
            self.root.set(directory)

    def start(self):
        if not self.root.get().strip():
            self.status.set('请选择保存目录')
            return
        self.state = 'scanning'
        self.status.set('正在扫描 BADGE 手势采集设备…')
        self.metrics.set('有效 0 · 缺号 0 · 拒收 0')
        self.submit('scan', scan())

    async def connect(self, candidate, root, purpose):
        session = Session(candidate, root, purpose)
        self.session = session
        try:
            recorder = await session.start()
        except BaseException:
            self.session = None
            raise
        self.watcher = asyncio.create_task(self.watch(session))
        return candidate.name, recorder.folder

    async def watch(self, session):
        while not session.disconnected.is_set():
            recorder = session.recorder
            self.events.put(('stats', (recorder.received, recorder.missing, recorder.rejected,
                                       session.active_label, session.notice), None))
            session.notice = ''
            await asyncio.sleep(0.25)
        if self.session is session:
            self.session = None
            self.events.put(('lost', session.recorder.folder, None))

    async def mark_interval(self, label, clicked):
        session = self.session
        if session is None:
            raise ValueError('设备已断开')
        try:
            reply = await session.mark(label, clicked)
        except ValueError:
            raise
        except Exception:
            await session.close('mark_failed')
            raise
        return reply.label

    def mark(self, label):
        self.submit('mark', self.mark_interval(label, time.monotonic_ns()))

    async def stop_session(self):
        session = self.session
        if session is None:
            raise ValueError('设备已断开，已保存已收数据')
        self.session = None
        try:
            await session.stop()
        finally:
            if self.watcher is not None:
                self.watcher.cancel()
        return session.recorder.folder

    def stop(self):
        self.state = 'stopping'
        self.status.set('正在停止并保存…')
        self.submit('stop', self.stop_session())

    def export(self):
        self.submit('export', asyncio.to_thread(export, Path(self.root.get())))

    def close(self):
        if self.state == 'closing':
            return
        self.state = 'closing'
        self.status.set('正在保存并关闭连接…')
        self.refresh()

        async def shutdown():
            try:
                if self.task is not None:
                    self.task.cancel()
                    await asyncio.gather(self.task, return_exceptions=True)
                if self.watcher is not None:
                    self.watcher.cancel()
                    await asyncio.gather(self.watcher, return_exceptions=True)
                if self.session is not None:
                    await self.session.close('application_closed')
            finally:
                self.events.put(('closed', None, None))

        asyncio.run_coroutine_threadsafe(shutdown(), self.loop)

    def poll(self):
        try:
            while True:
                name, value, error = self.events.get_nowait()
                if name == 'closed':
                    self.loop.call_soon_threadsafe(self.loop.stop)
                    self.ui.destroy()
                    return
                if self.state != 'closing':
                    self.handle(name, value, error)
        except Empty:
            self.ui.after(80, self.poll)

    def handle(self, name, value, error):
        if name == 'stats':
            if self.state == 'recording':
                count, missing, rejected, label, notice = value
                self.metrics.set(f'有效 {count} · 缺号 {missing} · 拒收 {rejected}')
                self.active = label
                if notice:
                    self.status.set(notice)
                self.refresh()
            return

        if name == 'lost':
            self.state = 'idle'
            self.active = NO_LABEL
            self.status.set(f'连接已断开，已保存 {value}')
            self.refresh()
            return

        self.busy = False
        if name == 'stop':
            self.state = 'idle'
            self.active = NO_LABEL
        if error:
            if name in ('scan', 'connect'):
                self.state = 'idle'
            self.status.set(f'操作失败  {error}')
        elif name == 'scan':
            self.state = 'idle'
            if not value:
                self.status.set('未发现兼容设备，请确认蓝牙开启、BADGE 已上电')
            else:
                index = 1
                if len(value) > 1:
                    choices = '\n'.join(f'{i}. {v.name} ({v.device.address})' for i, v in enumerate(value, 1))
                    index = simpledialog.askinteger('选择采集设备', choices, parent=self.ui,
                                                    minvalue=1, maxvalue=len(value))
                if index is not None:
                    self.state = 'connecting'
                    self.status.set(f'正在连接 {value[index - 1].name}…')
                    purpose = 'holdout' if self.purpose.get() == '验证' else 'train'
                    self.submit('connect', self.connect(value[index - 1], Path(self.root.get()), purpose))
                else:
                    self.status.set('已取消设备选择')
        elif name == 'connect':
            self.state = 'recording'
            self.status.set(f'正在录制 {value[0]} · {value[1].name}')
        elif name == 'mark' and self.state == 'recording':
            self.active = value
            self.status.set('标注区间已保存' if value == NO_LABEL else f'正在标注 {LABELS[value]}')
        elif name == 'stop':
            self.status.set(f'数据已保存到 {value}')
        elif name == 'export':
            self.status.set(f'已导出到 {value.folder}')
            missing = '、'.join(value.missing_train_labels)
            summary = f'训练 {value.train_rows} 行，验证 {value.holdout_rows} 行。'
            if missing:
                summary += f'\n训练集待补录类别：{missing}。'
            messagebox.showinfo('CSV 导出', f'{summary}\n\n{value.folder}', parent=self.ui)
        self.refresh()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    default = Path(__file__).resolve().parents[6] / 'log' / 'badge-gesture-ble-data'
    parser.add_argument('--out', type=Path, default=default, help='默认录制与导出目录')
    args = parser.parse_args()
    ui = tk.Tk()
    CaptureApp(ui, args.out)
    ui.mainloop()


if __name__ == '__main__':
    main()
