"""BADGE 端侧手势识别展示。"""
import argparse
import asyncio
import logging
import queue
import threading
import tkinter as tk
from tkinter import simpledialog, ttk
from datetime import datetime

from ble_session import monitor
from protocol import STATUS


class Display:
    def __init__(self, root):
        self.root = root
        root.title('BADGE 手势识别展示')
        root.configure(bg='#edf3f6')
        root.minsize(630, 530)
        self.messages = queue.SimpleQueue()
        self.generation = 0
        self.task = None
        self.timer = None
        self.closing = False
        self.state = tk.StringVar(value='未连接')
        self.device = tk.StringVar(value='BADGE')
        self.detail = tk.StringVar()
        self.note = tk.StringVar()
        self.loop = asyncio.new_event_loop()
        self.worker = threading.Thread(target=self.loop.run_forever, daemon=True)
        self.worker.start()
        panel = tk.Frame(root, bg='#edf3f6')
        panel.pack(fill='both', expand=True, padx=24, pady=20)
        top = tk.Frame(panel, bg='#edf3f6')
        top.pack(fill='x')
        self.button = tk.Button(top, text='开始测试', command=self.toggle, font=('Microsoft YaHei UI',12,'bold'),
                                fg='white', bg='#086761', activebackground='#005551', activeforeground='white',
                                width=11, relief='flat', bd=0, pady=8, cursor='hand2')
        self.button.pack(side='right')
        tk.Label(top, textvariable=self.device, font=('Segoe UI',14,'bold'), bg='#edf3f6', fg='#182e40').pack(anchor='w')
        tk.Label(top, textvariable=self.state, font=('Microsoft YaHei UI',10), bg='#edf3f6', fg='#09665d').pack(anchor='w')
        card = tk.Frame(panel, bg='#112f43')
        card.pack(fill='x', pady=(18,0))
        self.action = tk.Label(card, bg='#112f43', fg='white', font=('Microsoft YaHei UI',32,'bold'), text='等待连接')
        self.action.pack(pady=(20,2))
        tk.Label(card, textvariable=self.detail, bg='#112f43', fg='#9eebe0', font=('Microsoft YaHei UI',11)).pack(pady=(0,20))
        tk.Label(panel, textvariable=self.note, fg='#a0451b', bg='#edf3f6', anchor='w', width=1).pack(fill='x')
        tk.Label(panel, text='最近 10 次识别', bg='#edf3f6', fg='#182e40', font=('Microsoft YaHei UI',11,'bold')).pack(anchor='w',pady=(0,8))
        self.table = ttk.Treeview(panel, columns=('time','seq','label','confidence'), show='headings', height=10)
        for name, title in zip(self.table['columns'], ('接收时间','设备序号','手势','置信度')):
            self.table.heading(name, text=title)
            self.table.column(name, width=130, anchor='center')
        self.table.pack(fill='both',expand=True)
        root.protocol('WM_DELETE_WINDOW', self.close)
        root.after(40, self.poll)

    def clear(self, text):
        if self.timer is not None:
            self.root.after_cancel(self.timer)
            self.timer = None
        self.action.configure(text=text, fg='white')
        self.detail.set('')

    def show(self, event):
        if event.kind == STATUS:
            self.note.set('')
            self.state.set('已连接 · ' + event.name)
            self.clear('等待动作' if event.code == 0 else event.name)
            return
        self.clear({2:'←  左滑', 3:'右滑  →', 4:'↔  双摇'}[event.code])
        self.action.configure(fg='#6fefcb')
        self.detail.set(f'置信度 {event.pct}%     第 {event.seq} 号事件')
        self.note.set(f'缺少 {event.missing} 条通知' if event.missing else '')
        self.table.insert('',0, values=(datetime.now().strftime('%H:%M:%S.%f')[:-3], event.seq, event.name, f'{event.pct}%'))
        for row in self.table.get_children()[10:]:
            self.table.delete(row)
        self.timer = self.root.after(1500, self.clear, '等待动作')

    def toggle(self):
        if self.task is not None:
            self.generation += 1
            self.button.configure(state='disabled')
            self.state.set('正在停止')
            self.clear('已停止')
            self.loop.call_soon_threadsafe(self.task.cancel)
            return
        self.generation += 1
        generation = self.generation
        self.device.set('BADGE')
        self.table.delete(*self.table.get_children())
        self.note.set('')
        self.clear('等待连接')
        self.button.configure(text='停止', state='disabled')

        def emit(kind, data):
            self.messages.put((generation,kind,data))

        async def choose(matches):
            future = self.loop.create_future()
            emit('choose',(matches,future))
            return await future

        def start():
            task = self.loop.create_task(monitor(emit, choose))
            emit('started',task)
            task.add_done_callback(lambda _: emit('done',task))
        self.loop.call_soon_threadsafe(start)

    def close(self):
        self.closing = True
        if self.task is not None and self.button['state'] != 'disabled':
            self.toggle()

    def poll(self):
        while not self.messages.empty():
            generation,kind,data = self.messages.get()
            if kind == 'done' and data is self.task:
                self.task = None
                self.button.configure(text='开始测试',state='normal')
                if self.state.get() == '正在停止':
                    self.state.set('已停止')
                self.clear('等待连接')
                logging.info('已停止')
                continue
            if generation != self.generation:
                continue
            if kind == 'started':
                self.task = data
                self.button.configure(state='normal')
                if self.closing:
                    self.toggle()
            elif kind == 'choose':
                matches,future = data
                prompt = '\n'.join(f'{i}. {n}  {dev.address}' for i,(n,dev) in enumerate(matches,1))
                index = simpledialog.askinteger('选择设备',prompt,parent=self.root,minvalue=1,maxvalue=len(matches))
                if index is None:
                    self.toggle()
                else:
                    self.loop.call_soon_threadsafe(future.set_result,matches[index-1])
            elif kind == 'event':
                self.show(data)
                logging.info('设备 %s 状态或手势 %s 设备时间 %d ms 序号 %d',self.device.get(),data.name,data.ms,data.seq)
            elif kind == 'state':
                self.state.set(data)
                self.clear('等待连接' if '已连接' not in data else '等待就绪')
                logging.info('%s', data)
            elif kind == 'device':
                self.device.set(data)
                self.note.set('')
                logging.info('匹配应用设备 %s',data)
            elif kind == 'warning':
                self.note.set(data)
                logging.warning('%s',data)
        if self.closing and self.task is None and self.button['state'] != 'disabled':
            self.loop.call_soon_threadsafe(self.loop.stop)
            self.worker.join(timeout=1)
            if not self.worker.is_alive():
                self.loop.close()
            self.root.destroy()
            return
        self.root.after(40, self.poll)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--start', action='store_true')
    parser.add_argument('--log')
    args = parser.parse_args()
    logging.basicConfig(filename=args.log, encoding='utf-8', level=logging.INFO,
                        format='%(asctime)s %(levelname)s %(message)s')
    ui = tk.Tk()
    display = Display(ui)
    if args.start:
        ui.after(100, display.toggle)
    ui.mainloop()
