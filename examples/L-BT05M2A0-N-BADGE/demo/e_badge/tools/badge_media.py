"""Media preparation and USB transactions for the e_badge desktop tool."""
from contextlib import contextmanager
from dataclasses import dataclass
from pathlib import Path
import subprocess
import tempfile
import time

import imageio_ffmpeg
from PIL import Image
import serial

import upload_images as album
import upload_music as music


@dataclass(frozen=True)
class Media:
    data: bytes
    samples: int | None = None
    converted: bool = False

    @property
    def is_album(self):
        return self.samples is None

    @property
    def capacity(self):
        return album.CAPACITY if self.is_album else music.CAPACITY


def prepare_album(paths, delta):
    for path in paths:
        try:
            with Image.open(path, formats=["PNG", "GIF"]) as image:
                limit = 360 if image.format == "GIF" else 512
                if max(image.size) > limit:
                    raise ValueError(f"{image.format} 的宽高不能超过 {limit} 像素")
                image.verify()
        except (ValueError, OSError) as error:
            raise ValueError(f"{path.name} · {error}") from error
    bundle = album.build_bundle(paths, gif_lz4=delta, report=lambda message: None)
    return Media(bundle)


def prepare_music(path):
    if path.stat().st_size <= music.CAPACITY:
        data = path.read_bytes()
        try:
            return Media(data, music.inspect_mp3(data))
        except ValueError:
            pass
    # Bound the temporary output even for very long inputs. Never truncate a
    # track to make it fit: reaching the output limit is an import error.
    with tempfile.TemporaryDirectory() as directory:
        output = Path(directory) / "track.mp3"
        command = [imageio_ffmpeg.get_ffmpeg_exe(), "-nostdin", "-v", "error",
                   "-f", "mp3", "-i", str(path), "-map", "0:a:0", "-vn", "-map_metadata", "-1",
                   "-ac", "1", "-ar", "8000", "-codec:a", "libmp3lame", "-b:a", "32k",
                   "-write_xing", "0", "-id3v2_version", "0", "-fs", str(music.CAPACITY + 4096),
                   str(output)]
        result = subprocess.run(command, capture_output=True, timeout=120,
                                creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        if result.returncode or result.stderr.strip() or not output.is_file():
            raise ValueError("无法转换这首 MP3，请检查文件是否完整、是否含有可播放的音轨。")
        if output.stat().st_size > music.CAPACITY:
            raise ValueError("转码后超过音乐区容量，请选用较短的歌曲或预先压缩至更低码率。")
        data = output.read_bytes()
        return Media(data, music.inspect_mp3(data), converted=True)


@contextmanager
def connection(device):
    with serial.Serial(device, 115200, timeout=0.1, write_timeout=5) as port:
        port.dtr = True
        time.sleep(0.3)
        yield album.Link(port, 2)


def device_info(device):
    with connection(device) as link:
        capacity, flags = link.request(album.INFO)
        album.validate_target(capacity, album.query_layout(link))
        music_size, song = link.request(1)
        if music_size != music.CAPACITY:
            raise ValueError("音乐分区与 e_badge 不匹配，请核对设备和固件版本。")
        return (f"相册 {flags >> 8} 张  ·  音乐 {int(bool(song & 2))} 首  ·  "
                f"差分动画{'可用' if flags & album.SUPPORTS_EBD1 else '不可用'}")


def playback(device, play):
    with connection(device) as link:
        capacity, _ = link.request(1)
        if capacity != music.CAPACITY:
            raise ValueError("音乐分区与 e_badge 不匹配。")
        link.request(6 if play else 7)


def send_media(device, media, progress, *, erase_legacy=False):
    with connection(device) as link:
        if media.is_album:
            capacity, flags = link.request(album.INFO)
            album.validate_target(capacity, album.query_layout(link), flags,
                                  album.bundle_requires_ebd1(media.data))
            begin = album.BEGIN
        else:
            capacity, _ = link.request(1)
            if capacity != music.CAPACITY:
                raise ValueError("音乐分区与 e_badge 不匹配，已停止写入。")
            begin = 2
        if len(media.data) > capacity:
            raise ValueError("文件超过设备报告的容量。")
        link.timeout = 300
        progress(0, len(media.data))
        album.transfer(link, begin, media.data, 3 if erase_legacy else 1,
                       samples=media.samples, progress=progress)
