import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

from protocol import ACK, MARK_BEGIN, MARK_END, NO_LABEL, START, STATUS, Data, DeviceInfo, Reply, command, decode
from recording import Recording, export


class ProtocolTest(unittest.TestCase):
    def test_approved_wire_examples(self):
        self.assertEqual(command(START, 1, 0x12345678),
                         bytes.fromhex('01 01 01 00 78 56 34 12 FF 00'))
        packet = bytes.fromhex('01 01 78 56 34 12 64 00 00 00 E8 03 00 00 0C 00 DE FF E6 03')
        self.assertEqual(decode(packet), Data(0x12345678, 100, 1000, 12, -34, 998))
        with self.assertRaises(ValueError):
            decode(packet[:-1])


class RecordingTest(unittest.TestCase):
    def test_marker_boundaries_and_loss_do_not_leak_into_training(self):
        with TemporaryDirectory() as folder:
            root = Path(folder)
            recorder = Recording(root, DeviceInfo(10, 4000, 125, 42), 1, 'train')
            recorder.reply(Reply(ACK, 1, 1, START, 0, 100, 1000, NO_LABEL, 1))
            recorder.reply(Reply(ACK, 1, 2, MARK_BEGIN, 0, 100, 1000, 2, 1))
            for seq in range(100, 231):
                if seq != 228:
                    recorder.sample(Data(1, seq, seq * 10, 8, -10, -1000))
            recorder.reply(Reply(ACK, 1, 3, MARK_END, 0, 230, 2300, NO_LABEL, 1))
            recorder.close('test')
            result = export(root)
            train = (result.folder / 'train.csv').read_text(encoding='utf-8').splitlines()
            self.assertEqual(len(train), 129)
            self.assertEqual(train[0], 'acc_x_mg,acc_y_mg,acc_z_mg,class,session_id')
            self.assertTrue(all(row == '8,-10,-1000,2,1' for row in train[1:]))
            self.assertEqual(recorder.missing, 1)

    def test_sensor_fault_preserves_and_excludes_unfinished_label(self):
        with TemporaryDirectory() as folder:
            root = Path(folder)
            recorder = Recording(root, DeviceInfo(10, 4000, 125, 42), 1, 'train')
            recorder.reply(Reply(ACK, 1, 1, START, 0, 0, 0, NO_LABEL, 1))
            recorder.reply(Reply(ACK, 1, 2, MARK_BEGIN, 0, 0, 0, 2, 1))
            for seq in range(150):
                recorder.sample(Data(1, seq, seq * 10, 1, 2, -1000))
            recorder.reply(Reply(STATUS, 1, 0, 0, 6, 150, 1500, NO_LABEL, 1))
            recorder.close('disconnect')
            self.assertEqual(recorder.received, 150)
            self.assertIn('"kind": "incomplete"', (recorder.folder / 'markers.jsonl').read_text('utf-8'))
            with self.assertRaises(ValueError):
                export(root)


if __name__ == '__main__':
    unittest.main()
