"""仅在隐藏窗口中验证界面，不操作蓝牙。"""
import tkinter as tk
import unittest

from app import Display
from protocol import Event, GESTURE, STATUS


class DisplayTests(unittest.TestCase):
    def test_history_and_timer(self):
        root = tk.Tk()
        root.withdraw()
        display = Display(root)
        try:
            display.show(Event(STATUS, 0, 0, 0, 0))
            for seq in range(11):
                display.show(Event(GESTURE, 2, 96, seq, 50 * seq))
                self.assertEqual(len(display.table.get_children()), min(seq + 1, 10))
            self.assertIn('左滑', display.action['text'])
            self.assertEqual(display.table.item(display.table.get_children()[0], 'values')[1], '10')
            root.after(400, display.show, Event(GESTURE, 3, 98, 11, 1400))
            root.after(1650, root.quit)
            root.mainloop()
            self.assertIn('右滑', display.action['text'])
            root.after(450, root.quit)
            root.mainloop()
            self.assertEqual(display.action['text'], '等待动作')
            display.show(Event(GESTURE, 4, 91, 12, 3500))
            display.show(Event(STATUS, 3, 0, 0, 3501))
            self.assertEqual(display.action['text'], '模型异常')
            self.assertIsNone(display.timer)
            self.assertEqual(len(display.table.get_children()), 10)
        finally:
            display.close()
            root.mainloop()
