"""保存原始采样与标注，并按连续片段导出 Nordic Edge AI Lab CSV。"""

import csv
import json
from dataclasses import asdict, dataclass
from datetime import datetime
from pathlib import Path
from uuid import uuid4

from protocol import ACK, HALF, LABELS, MASK, MARK_BEGIN, MARK_END, START, STATUS, STOP


RAW_HEADER = ('segment', 'seq', 't_ms', 'acc_x_mg', 'acc_y_mg', 'acc_z_mg')
TRAIN_HEADER = ('acc_x_mg', 'acc_y_mg', 'acc_z_mg', 'class', 'session_id')
WINDOW_SAMPLES = 128


def new_folder(root, prefix):
    folder = Path(root) / f'{prefix}-{datetime.now():%Y%m%d-%H%M%S}-{uuid4().hex[:8]}'
    folder.mkdir(parents=True)
    return folder


class Recording:
    def __init__(self, root, info, session, purpose):
        if purpose not in ('train', 'holdout'):
            raise ValueError('录制用途必须为训练或验证')
        self.folder = new_folder(root, 'session')
        self.session = session
        self.info = info
        self.purpose = purpose
        self._raw = (self.folder / 'samples.csv').open('x', newline='', encoding='utf-8')
        self._events = (self.folder / 'markers.jsonl').open('x', encoding='utf-8')
        self._rows = csv.writer(self._raw)
        self._rows.writerow(RAW_HEADER)
        self.received = self.missing = self.rejected = self.segment = 0
        self._last = None
        self._active = None
        self._broken = False
        self._start_seq = None
        self._closed = False

    def _event(self, kind, **fields):
        self._events.write(json.dumps({'kind': kind, **fields}, ensure_ascii=False) + '\n')
        self._events.flush()

    def _interrupt_label(self, reason):
        if self._active is not None:
            self._event('incomplete', **self._active, reason=reason)
            self._active = None

    def note_invalid(self):
        self.rejected += 1
        self._broken = True

    def sample(self, sample):
        if self._closed or sample.session != self.session:
            return
        if self._start_seq is None:
            self.note_invalid()
            return
        if self._last is not None:
            seq_delta = (sample.seq - self._last.seq) & MASK
            time_delta = (sample.t_ms - self._last.t_ms) & MASK
            if not 1 <= seq_delta < HALF or not 1 <= time_delta < HALF:
                self.note_invalid()
                return
            self.missing += seq_delta - 1
            if seq_delta != 1 or not 5 <= time_delta <= 15:
                self._broken = True
        else:
            prefix_loss = (sample.seq - self._start_seq) & MASK
            if prefix_loss >= HALF:
                self.note_invalid()
                return
            self.missing += prefix_loss
        if self._broken and self._last is not None:
            self.segment += 1
        self._broken = False
        self._last = sample
        self._rows.writerow((self.segment, sample.seq, sample.t_ms, sample.x, sample.y, sample.z))
        self.received += 1
        if self.received % 25 == 0:
            self._raw.flush()

    def reply(self, reply, click_ns=None):
        if self._closed or reply.session != self.session:
            return
        if reply.kind == STATUS:
            self._broken = True
            self._event('status', seq=reply.seq, t_ms=reply.t_ms, code=reply.code)
            if reply.code:
                self._interrupt_label('sensor_fault')
            return
        if reply.kind != ACK or reply.code:
            return
        if reply.opcode == START:
            self._start_seq = reply.seq
            self._event('start', seq=reply.seq, t_ms=reply.t_ms)
        elif reply.opcode == MARK_BEGIN:
            self._active = {'label': reply.label, 'first': reply.seq, 'first_ms': reply.t_ms,
                            'begin_click_ns': click_ns}
            self._event('begin', **self._active)
        elif reply.opcode == MARK_END and self._active is not None:
            self._event('complete', **self._active, end=reply.seq, end_ms=reply.t_ms,
                        end_click_ns=click_ns)
            self._active = None
        elif reply.opcode == STOP:
            if self._last is not None:
                remaining = (reply.seq - self._last.seq) & MASK
                if 1 <= remaining < HALF:
                    self.missing += remaining - 1
            self._interrupt_label('stop')
            self._event('stop', seq=reply.seq, t_ms=reply.t_ms)

    def close(self, reason):
        if self._closed:
            return
        self._closed = True
        self._interrupt_label(reason)
        self._raw.close()
        self._events.close()
        metadata = {'device': asdict(self.info), 'session': self.session, 'purpose': self.purpose,
                    'reason': reason, 'samples': self.received, 'missing': self.missing,
                    'rejected': self.rejected, 'segments': self.segment + bool(self.received)}
        (self.folder / 'session.json').write_text(json.dumps(metadata, indent=2) + '\n', encoding='utf-8')


def _labeled_segments(folder):
    with (folder / 'samples.csv').open(newline='', encoding='utf-8') as stream:
        rows = [(int(row['segment']), int(row['seq']), *(int(row[k]) for k in RAW_HEADER[3:]))
                for row in csv.DictReader(stream)]
    with (folder / 'markers.jsonl').open(encoding='utf-8') as events:
        markers = [json.loads(line) for line in events]

    for marker in markers:
        if marker['kind'] != 'complete':
            continue
        width = (marker['end'] - marker['first']) & MASK
        if not 0 < width < HALF or not 0 <= marker['label'] < len(LABELS):
            continue
        segments = {}
        for segment, seq, x, y, z in rows:
            if ((seq - marker['first']) & MASK) < width:
                segments.setdefault(segment, []).append((x, y, z, marker['label']))
        for segment, samples in segments.items():
            if len(samples) >= WINDOW_SAMPLES:
                yield marker, segment, samples


@dataclass(frozen=True, slots=True)
class ExportResult:
    folder: Path
    train_rows: int
    holdout_rows: int
    missing_train_labels: tuple


def export(root):
    root = Path(root)
    groups = {'train': [], 'holdout': []}
    for folder in sorted(root.glob('session-*')):
        metadata_file = folder / 'session.json'
        if not metadata_file.is_file():
            continue
        metadata = json.loads(metadata_file.read_text(encoding='utf-8'))
        if metadata['purpose'] not in groups:
            continue
        info = metadata['device']
        if (info['period_ms'], info['range_mg'], info['odr_hz']) != (10, 4000, 125):
            raise ValueError(f'录制采样配置不匹配：{folder.name}')
        for marker, segment, samples in _labeled_segments(folder):
            groups[metadata['purpose']].append((folder.name, marker, segment, samples))

    if not any(groups.values()):
        raise ValueError('没有可导出的完整标注。每个连续片段至少需要 128 个样本。')
    output = new_folder(root, 'export')
    counts = {'train': 0, 'holdout': 0}
    seen = set()
    index = []
    next_id = 1
    for purpose, groups_for_file in groups.items():
        with (output / f'{purpose}.csv').open('x', newline='', encoding='utf-8') as stream:
            rows = csv.writer(stream)
            rows.writerow(TRAIN_HEADER)
            for folder, marker, segment, samples in groups_for_file:
                rows.writerows((*sample, next_id) for sample in samples)
                counts[purpose] += len(samples)
                if purpose == 'train':
                    seen.add(marker['label'])
                index.append({'session_id': next_id, 'recording': folder, 'purpose': purpose,
                              'segment': segment, 'rows': len(samples), 'marker': marker})
                next_id += 1
    (output / 'index.json').write_text(json.dumps(index, indent=2) + '\n', encoding='utf-8')
    return ExportResult(output, counts['train'], counts['holdout'],
                        tuple(label for value, label in enumerate(LABELS) if value not in seen))
