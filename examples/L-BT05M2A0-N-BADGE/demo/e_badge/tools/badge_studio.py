"""Qt desktop importer for the e_badge album and music partitions."""
from pathlib import Path
import sys

from PySide6.QtCore import Qt, QThread, Signal, QRectF, QSize, QSaveFile, QIODevice, QSignalBlocker
from PySide6.QtGui import QColor, QFont, QIcon, QMovie, QPainter, QPainterPath, QPixmap
from PySide6.QtWidgets import (
    QApplication, QCheckBox, QComboBox, QFileDialog, QFrame, QHBoxLayout, QLabel,
    QListWidget, QListWidgetItem, QMessageBox, QProgressBar, QPushButton,
    QStackedWidget, QTabBar, QVBoxLayout, QWidget,
)
from serial.tools import list_ports

import badge_media as media
import upload_images as album

ROOT = Path(sys._MEIPASS) if getattr(sys, "frozen", False) else Path(__file__).resolve().parents[1]
ICONS = ROOT / "assets/icons/svg/day/apps"


def icon(name):
    return QIcon(str(ICONS / name))


def button(text, action, role=""):
    widget = QPushButton(text)
    widget.setObjectName(role)
    widget.setCursor(Qt.CursorShape.PointingHandCursor)
    widget.clicked.connect(action)
    return widget


def label(text, role=""):
    widget = QLabel(text)
    widget.setObjectName(role)
    widget.setTextFormat(Qt.TextFormat.PlainText)
    return widget


def size_text(size):
    return f"{size / 1024:.1f} KiB" if size < 1048576 else f"{size / 1048576:.2f} MiB"


class Job(QThread):
    progress = Signal(int, int)

    def __init__(self, operation, done, offer_legacy, parent):
        super().__init__(parent)
        self.operation = operation
        self.done = done
        self.offer_legacy = offer_legacy
        self.result = None
        self.error = None

    def run(self):
        try:
            self.result = self.operation(self.progress.emit)
        except Exception as error:
            self.error = error


class Preview(QWidget):
    def __init__(self):
        super().__init__()
        self.setMinimumSize(238, 238)
        self.movie = None
        self.picture = QPixmap()
        self.placeholder = True

    def show_file(self, path, music=False):
        if self.movie:
            self.movie.stop()
            self.movie.deleteLater()
            self.movie = None
        self.placeholder = not path or music
        if self.placeholder:
            self.picture = icon("08-music.svg" if music else "01-album.svg").pixmap(112, 112)
        elif path.suffix.lower() == ".gif":
            self.movie = QMovie(str(path))
            self.movie.frameChanged.connect(self.show_frame)
            self.movie.start()
            self.show_frame()
        else:
            self.picture = QPixmap(str(path))
        self.update()

    def show_frame(self):
        if self.movie:
            self.picture = self.movie.currentPixmap()
            self.update()

    def paintEvent(self, event):
        painter = QPainter(self)
        painter.setRenderHints(QPainter.RenderHint.Antialiasing | QPainter.RenderHint.SmoothPixmapTransform)
        side = min(self.width(), self.height(), 300) - 10
        circle = QRectF((self.width()-side)/2, (self.height()-side)/2, side, side)
        painter.setPen(Qt.PenStyle.NoPen)
        painter.setBrush(QColor("#242337"))
        painter.drawEllipse(circle)
        circle.adjust(6, 6, -6, -6)
        clip = QPainterPath()
        clip.addEllipse(circle)
        painter.setClipPath(clip)
        painter.fillRect(circle, QColor("#fffdf8"))
        if not self.picture.isNull():
            w, h = self.picture.width(), self.picture.height()
            scale = circle.width() / max(360, w, h)
            if self.placeholder:
                scale = circle.width() * 0.43 / w
            target = QRectF(0, 0, w * scale, h * scale)
            target.moveCenter(circle.center())
            painter.drawPixmap(target, self.picture, QRectF(self.picture.rect()))


class Studio(QWidget):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("电子吧唧 · 媒体助手")
        self.setWindowIcon(icon("01-album.svg"))
        self.resize(920, 658)
        self.setAcceptDrops(True)
        self.job = None
        self.files = [[], []]
        self.prepared = [None, None]
        self.messages = ["请选择 PNG 或 GIF 图片", "请选择一首 MP3"]
        self.setObjectName("studio")
        layout = QVBoxLayout(self)
        layout.setContentsMargins(26, 22, 26, 22)
        layout.setSpacing(16)

        self.workspace = QWidget()
        body = QVBoxLayout(self.workspace)
        body.setContentsMargins(0, 0, 0, 0)
        body.setSpacing(14)
        layout.addWidget(self.workspace, 1)
        top = QHBoxLayout()
        top.addWidget(label("电子吧唧", "brand"))
        top.addWidget(label("媒体助手", "subtitle"))
        top.addStretch()
        self.ports = QComboBox()
        self.ports.setFixedWidth(268)
        self.ports.currentIndexChanged.connect(self.port_changed)
        top.addWidget(self.ports)
        top.addWidget(button("刷新", self.refresh_ports))
        self.query = button("读取设备", self.read_device)
        top.addWidget(self.query)
        body.addLayout(top)

        nav = QHBoxLayout()
        self.tabs = QTabBar()
        self.tabs.setDrawBase(False)
        self.tabs.setIconSize(QSize(26, 26))
        self.tabs.addTab(icon("01-album.svg"), "相册")
        self.tabs.addTab(icon("08-music.svg"), "音乐")
        nav.addWidget(self.tabs)
        nav.addStretch()
        self.device_status = label("请连接 CON1 USB，选择串口后读取设备", "muted")
        nav.addWidget(self.device_status)
        body.addLayout(nav)

        content = QHBoxLayout()
        content.setSpacing(16)
        body.addLayout(content, 1)
        files_panel = QFrame()
        files_panel.setObjectName("panel")
        left = QVBoxLayout(files_panel)
        left.setContentsMargins(18, 16, 18, 16)
        left.setSpacing(12)
        content.addWidget(files_panel, 3)
        file_header = QHBoxLayout()
        self.count = label("", "heading")
        file_header.addWidget(self.count)
        file_header.addStretch()
        self.add = button("＋ 添加图片", self.choose, "accent")
        file_header.addWidget(self.add)
        left.addLayout(file_header)

        self.stack = QStackedWidget()
        self.empty = button("", self.choose, "drop")
        self.stack.addWidget(self.empty)
        self.items = QListWidget()
        self.items.setIconSize(QSize(42, 42))
        self.items.currentRowChanged.connect(self.select)
        self.stack.addWidget(self.items)
        left.addWidget(self.stack, 1)
        self.hint = label("", "muted")
        self.hint.setWordWrap(True)
        left.addWidget(self.hint)
        options = QHBoxLayout()
        self.delta = QCheckBox("GIF 差分压缩 · LZ4")
        self.delta.setChecked(True)
        self.delta.setToolTip("在电脑端合成 GIF，设备只刷新变化区域。资源包可能变大。")
        self.delta.toggled.connect(self.prepare)
        options.addWidget(self.delta)
        self.play = button("设备播放", lambda: self.control(True))
        self.stop = button("停止", lambda: self.control(False))
        options.addWidget(self.play)
        options.addWidget(self.stop)
        options.addStretch()
        self.up = button("上移", lambda: self.move_file(-1))
        self.down = button("下移", lambda: self.move_file(1))
        self.remove = button("移除", self.remove_file)
        for control in (self.up, self.down, self.remove):
            options.addWidget(control)
        left.addLayout(options)

        preview_panel = QFrame()
        preview_panel.setObjectName("panel")
        right = QVBoxLayout(preview_panel)
        right.setContentsMargins(16, 16, 16, 16)
        right.setSpacing(9)
        content.addWidget(preview_panel, 2)
        self.preview_title = label("", "heading")
        right.addWidget(self.preview_title)
        self.preview = Preview()
        right.addWidget(self.preview, 1)
        self.caption = label("", "muted")
        self.caption.setAlignment(Qt.AlignmentFlag.AlignCenter)
        right.addWidget(self.caption)
        self.capacity = label("")
        self.capacity.setAlignment(Qt.AlignmentFlag.AlignCenter)
        right.addWidget(self.capacity)
        self.meter = QProgressBar()
        self.meter.setTextVisible(False)
        self.meter.setFixedHeight(7)
        right.addWidget(self.meter)

        footer = QHBoxLayout()
        self.status = label("")
        self.status.setWordWrap(True)
        self.status.setMinimumWidth(240)
        self.status.setTextInteractionFlags(Qt.TextInteractionFlag.TextSelectableByMouse)
        footer.addWidget(self.status, 1)
        self.export = button("导出资源包", self.save)
        self.send = button("导入相册", self.confirm, "primary")
        footer.addWidget(self.export)
        footer.addWidget(self.send)
        layout.addLayout(footer)
        self.progress = QProgressBar()
        self.progress.setTextVisible(False)
        self.progress.setFixedHeight(6)
        self.progress.hide()
        layout.addWidget(self.progress)
        self.tabs.currentChanged.connect(self.show_page)
        self.refresh_ports()
        self.show_page()

    @property
    def page(self):
        return self.tabs.currentIndex()

    def refresh_ports(self):
        last = self.ports.currentData()
        self.ports.clear()
        for port in sorted(list_ports.comports()):
            self.ports.addItem(f"{port.device}  ·  {port.description}", port.device)
        if not self.ports.count():
            self.ports.addItem("未发现串口", None)
        elif last and self.ports.findData(last) >= 0:
            self.ports.setCurrentIndex(self.ports.findData(last))
        else:
            self.ports.setPlaceholderText("选择设备串口")
            self.ports.setCurrentIndex(-1)
        self.port_changed()

    def port_changed(self):
        self.device_status.setText("点击「读取设备」查看相册和音乐状态" if self.ports.currentData()
                                   else "请连接 CON1 USB，选择串口后读取设备")
        self.update_buttons()

    def show_page(self):
        music = self.page == 1
        self.add.setText("选择 MP3" if music else "＋ 添加图片")
        self.empty.setText("拖入一首 MP3\n或点击此处选择文件" if music else
                           "拖入 PNG / GIF 图片\n或点击此处选择文件")
        self.hint.setText("设备仅保留一首歌。普通 MP3 将自动转为 8 kHz 单声道。" if music else
                          "PNG 最大 512 × 512，GIF 最大 360 × 360。导入将替换整个相册。")
        self.preview_title.setText("歌曲信息" if music else "圆屏预览")
        self.send.setText("导入音乐" if music else "导入相册")
        for widget in (self.delta, self.up, self.down, self.export):
            widget.setVisible(not music)
        for widget in (self.play, self.stop):
            widget.setVisible(music)
        self.repopulate(0)
        self.status.setText(self.messages[self.page])

    def repopulate(self, row):
        paths = self.files[self.page]
        self.count.setText("待导入歌曲" if self.page else f"图片列表   {len(paths)} / 16")
        # A clear or focus change can emit an old row index mid-rebuild.
        with QSignalBlocker(self.items):
            self.items.clear()
            for path in paths:
                image = icon("08-music.svg") if self.page else QIcon(str(path))
                item = QListWidgetItem(image, path.name)
                item.setToolTip(str(path))
                self.items.addItem(item)
            self.stack.setCurrentIndex(int(bool(paths)))
            self.items.setCurrentRow(min(row, len(paths)-1))
        self.select()
        self.show_capacity()

    def select(self):
        row = self.items.currentRow()
        paths = self.files[self.page]
        path = paths[row] if 0 <= row < len(paths) else None
        self.preview.show_file(path, self.page == 1)
        if not self.page:
            picture = self.preview.picture
            self.caption.setText(f"{picture.width()} × {picture.height()}  ·  {path.suffix[1:].upper()}"
                                 if path else "360 × 360 圆形屏幕")
        self.update_buttons()

    def update_buttons(self):
        selected = self.items.currentRow()
        port = bool(self.ports.currentData())
        ready = self.prepared[self.page] is not None and not self.job
        self.up.setEnabled(selected > 0)
        self.down.setEnabled(0 <= selected < self.items.count()-1)
        self.remove.setEnabled(selected >= 0)
        self.query.setEnabled(port)
        self.play.setEnabled(port)
        self.stop.setEnabled(port)
        self.export.setEnabled(ready)
        self.send.setEnabled(ready and port)

    def choose(self):
        if self.page:
            path, _ = QFileDialog.getOpenFileName(self, "选择歌曲", "", "MP3 音乐 (*.mp3)")
            if path:
                self.add_files([Path(path)])
        else:
            paths, _ = QFileDialog.getOpenFileNames(self, "选择相册图片", "", "相册图片 (*.png *.gif)")
            if paths:
                self.add_files([Path(path) for path in paths])

    def dragEnterEvent(self, event):
        if not self.job and event.mimeData().hasUrls():
            event.acceptProposedAction()

    def dropEvent(self, event):
        if self.job:
            return
        paths = [Path(url.toLocalFile()) for url in event.mimeData().urls() if url.isLocalFile()]
        if paths:
            self.add_files(paths)
            event.acceptProposedAction()

    def add_files(self, paths):
        if self.page:
            if len(paths) != 1 or paths[0].suffix.lower() != ".mp3":
                QMessageBox.warning(self, "文件类型", "请一次选择一首 MP3。")
                return
            new = paths
        else:
            new = list(dict.fromkeys(self.files[0] + paths))
            if len(new) > album.MAX_FILES or any(p.suffix.lower() not in (".gif", ".png") for p in new):
                QMessageBox.warning(self, "相册限制", "最多选择 16 张 PNG 或 GIF 图片。")
                return
        self.files[self.page] = new
        self.prepare(row=len(new)-1)

    def remove_file(self):
        row = self.items.currentRow()
        self.files[self.page].pop(row)
        self.prepare(row=row)

    def move_file(self, direction):
        row = self.items.currentRow()
        paths = self.files[0]
        paths.insert(row + direction, paths.pop(row))
        self.prepare(row=row + direction)

    def prepare(self, checked=False, *, row=None):
        page = self.page
        paths = self.files[page].copy()
        self.prepared[page] = None
        self.repopulate(max(0, self.items.currentRow()) if row is None else row)
        if not paths:
            self.message("请选择一首 MP3" if page else "请选择 PNG 或 GIF 图片")
            return
        delta = self.delta.isChecked()
        self.run("正在检查并转换音乐…" if page else "正在检查图片并生成资源包…",
                 lambda progress: media.prepare_music(paths[0]) if page else media.prepare_album(paths, delta),
                 self.prepared_ok)

    def prepared_ok(self, data):
        self.prepared[self.page] = data
        self.show_capacity()
        self.message("已转为 8 kHz 单声道，原文件已保留" if data.converted else "文件已就绪")
        self.update_buttons()

    def show_capacity(self):
        data = self.prepared[self.page]
        used = len(data.data) if data else 0
        limit = media.music.CAPACITY if self.page else album.CAPACITY
        self.capacity.setText(f"已选 {size_text(used)}  /  {limit // 1024:,} KiB")
        self.meter.setRange(0, limit)
        self.meter.setValue(used)
        if self.page:
            seconds = data.samples // 8000 if data else 0
            self.caption.setText(f"{seconds//60:02d}:{seconds%60:02d}  ·  8 kHz  ·  单声道"
                                 if data else "MP3  ·  8 kHz 单声道")

    def save(self):
        name, _ = QFileDialog.getSaveFileName(self, "导出相册资源包", "album.ebal", "相册资源包 (*.ebal)")
        if not name:
            return
        output = QSaveFile(name)
        data = self.prepared[0].data
        if (not output.open(QIODevice.OpenModeFlag.WriteOnly) or output.write(data) != len(data)
                or not output.commit()):
            QMessageBox.warning(self, "导出失败", output.errorString())
            return
        self.message(f"已导出 {Path(name).name}")

    def read_device(self):
        device = self.ports.currentData()
        self.device_status.setText("正在读取设备…")
        self.run(f"正在查询 {device}…", lambda progress: media.device_info(device), self.info_ok)

    def info_ok(self, text):
        self.device_status.setText(text)
        self.message("设备信息已更新")

    def control(self, play):
        device = self.ports.currentData()
        self.run("正在发送播放指令…", lambda progress: media.playback(device, play),
                 lambda result: self.message("设备已开始播放" if play else "设备已停止播放"))

    def confirm(self, checked=False, *, legacy=False):
        device = self.ports.currentData()
        data = self.prepared[self.page]
        target = "音乐" if self.page else "相册"
        selection = self.files[1][0].name if self.page else f"{len(self.files[0])} 张图片"
        text = (f"将向 {device} 写入 {selection}（{size_text(len(data.data))}），"
                f"并清除设备{target}分区中的原有内容。\n\n请先退出相册、停止音频，写入期间保持 USB 连接。")
        if legacy:
            text += "\n\n检测到此分区内还有旧版音频数据。继续将永久删除这些旧数据。"
        dialog = QMessageBox(QMessageBox.Icon.Warning, "删除旧版音频并继续？" if legacy else f"替换设备{target}？",
                             text, parent=self)
        dialog.setTextFormat(Qt.TextFormat.PlainText)
        accept = dialog.addButton("删除旧数据并写入" if legacy else "确认替换", QMessageBox.ButtonRole.AcceptRole)
        cancel = dialog.addButton("取消", QMessageBox.ButtonRole.RejectRole)
        dialog.setDefaultButton(cancel)
        dialog.exec()
        if dialog.clickedButton() != accept:
            return
        self.device_status.setText("正在校验设备…")
        self.run("正在核对分区和固件…",
                 lambda progress: media.send_media(device, data, progress, erase_legacy=legacy),
                 lambda result: self.message(f"{target}导入完成，设备已校验数据"), offer_legacy=not legacy)

    def message(self, text):
        self.messages[self.page] = text
        self.status.setText(text)

    def run(self, title, operation, done, offer_legacy=False):
        if self.job:
            return
        self.job = Job(operation, done, offer_legacy, self)
        self.workspace.setEnabled(False)
        self.update_buttons()
        self.status.setText(title)
        self.progress.setRange(0, 0)
        self.progress.show()
        self.job.progress.connect(self.show_progress)
        self.job.finished.connect(self.finished)
        self.job.start()

    def show_progress(self, cursor, total):
        if not cursor:
            self.status.setText("正在准备设备存储空间，请保持连接…")
        elif cursor == total:
            self.status.setText("正在校验写入数据…")
        else:
            self.progress.setRange(0, total)
            self.progress.setValue(cursor)
            self.status.setText(f"正在写入  {cursor * 100 // total}%   ·   {size_text(cursor)} / {size_text(total)}")

    def finished(self):
        job = self.job
        self.job = None
        job.deleteLater()
        self.workspace.setEnabled(True)
        self.progress.hide()
        self.update_buttons()
        if self.device_status.text().startswith("正在"):
            self.device_status.setText("点击「读取设备」更新设备信息")
        error = job.error
        if not error:
            job.done(job.result)
            return
        if isinstance(error, album.DeviceError) and error.code == -17 and job.offer_legacy and error.command in (2, album.BEGIN):
            self.message("发现旧版音频数据，已暂停导入")
            self.confirm(legacy=True)
            return
        if isinstance(error, TimeoutError):
            text = "设备未响应。请检查 CON1 串口、固件版本，并关闭串口监视器。"
        elif isinstance(error, album.DeviceError):
            text = {-16: "设备忙，请退出相册并停止音频。",
                    -19: "设备存储不可用。", -74: "文件损坏或固件不支持此格式。"}.get(error.code, str(error))
        elif "firmware lacks EBD1" in str(error):
            text = "设备固件不支持差分动画。请取消勾选 GIF 差分压缩，或更新固件后重试。"
        elif "album layout" in str(error) or "device reports album capacity" in str(error):
            text = "设备相册分区不匹配，请核对固件版本。已停止写入。"
        elif "exceeds available album space" in str(error) or "exceeds capacity" in str(error):
            text = "相册资源包超过 2,093,056 字节。请减少图片、缩小尺寸或取消 GIF 差分压缩。"
        elif "device cursor mismatch" in str(error):
            text = "设备接收进度与电脑不一致，传输已中止，请重新导入。"
        else:
            text = str(error)
        self.message("操作失败，请检查文件或设备后重试")
        QMessageBox.warning(self, "操作失败", text)

    def closeEvent(self, event):
        if self.job:
            event.ignore()
            self.status.setText("任务执行中，请等待完成后关闭。")
        else:
            event.accept()


def main():
    app = QApplication(sys.argv)
    app.setStyle("Fusion")
    app.setFont(QFont("Microsoft YaHei UI", 10))
    app.setStyleSheet((ROOT / "tools/studio.qss").read_text(encoding="utf-8"))
    window = Studio()
    window.show()
    sys.exit(app.exec())


if __name__ == "__main__":
    main()
