"""Prepare private Creamery playback files locally. Requires FFmpeg and the artist's sources."""
import argparse
import pathlib
import struct
import subprocess
import tempfile

FPS, SECONDS, WIDTH, HEIGHT = 24, 180, 960, 540
COUNT = FPS * SECONDS


def pack(movie, audio, target):
    target.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=target) as stage:
        root = pathlib.Path(stage)
        pcm = root / "creamery.pcm"
        video = root / "creamery.reel"
        cmd = ["ffmpeg", "-v", "error", "-nostdin"]
        subprocess.run(cmd + ["-i", str(audio), "-map", "0:a:0", "-ac", "2", "-ar",
                              "48000", "-f", "s16le", str(pcm)], check=True)
        if pcm.stat().st_size != 48000 * 4 * SECONDS:
            raise ValueError("Expected 180 seconds of stereo sound")
        subprocess.run(cmd + ["-i", str(movie), "-map", "0:v:0", "-an", "-vf",
                              f"fps={FPS},scale={WIDTH}:{HEIGHT}:flags=lanczos", "-threads", "4",
                              "-c:v", "mjpeg", "-pix_fmt", "yuvj420p", "-q:v", "3",
                              str(root / "%05d.jpg")], check=True)
        frames = sorted(root.glob("*.jpg"))
        if len(frames) != COUNT:
            raise ValueError("Expected a three-minute film")
        with video.open("wb") as reel:
            reel.write(b"SESTRAM1" + struct.pack("<4I", WIDTH, HEIGHT, FPS, COUNT))
            reel.write(bytes(4 * (COUNT + 1)))
            offsets = []
            for frame in frames:
                data = frame.read_bytes()
                if not 32 <= len(data) <= 2**20:
                    raise ValueError("Unexpected JPEG size")
                offsets.append(reel.tell())
                reel.write(data)
            offsets.append(reel.tell())
            reel.seek(24)
            reel.write(struct.pack(f"<{COUNT + 1}I", *offsets))
        for item in (pcm, video):
            item.replace(target / item.name)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("movie", type=pathlib.Path)
    cli.add_argument("audio", type=pathlib.Path)
    cli.add_argument("assets", type=pathlib.Path)
    args = cli.parse_args()
    pack(args.movie, args.audio, args.assets)
