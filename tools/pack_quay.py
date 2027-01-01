"""Make the five private listening loops from the three supplied masters."""
import argparse
import subprocess
from pathlib import Path
import numpy as np


def main():
    parser = argparse.ArgumentParser()
    for track in ("requiem", "olga", "kobolds", "output"):
        parser.add_argument(track, type=Path)
    parser.add_argument("--march", type=Path, help="private 48 kHz stereo Creamery master")
    a = parser.parse_args()
    sr = 24000
    n, overlap = 48*sr, 2*sr
    loops = []
    for source, start in [(a.kobolds,214), (a.requiem,625), (a.olga,807),
                          (a.kobolds,480), (a.olga,287)]:
        samples = subprocess.check_output(
            ["ffmpeg", "-v", "error", "-ss", str(start), "-i", str(source), "-t", "50",
             "-ar", str(sr), "-ac", "2", "-f", "f32le", "-"])
        buf = np.frombuffer(samples, dtype="<f4").reshape(-1,2).astype("float64")
        if len(buf) != n+overlap or not np.isfinite(buf).all():
            raise ValueError(f"Check input {source}")
        u = np.linspace(0,np.pi/2,overlap)[:,None]
        buf[:overlap] = buf[:overlap]*np.sin(u)+buf[n:]*np.cos(u)
        buf = buf[:n]
        buf *= min(.10 / max(1e-6, np.mean(buf**2)**.5),.9 / max(1e-6,np.max(abs(buf))))
        if len(loops)==3 and a.march:
            # The gallery reads the last breaths of the installation through
            # the visitor's cuts. Do not modify the installation master.
            master = np.fromfile(a.march, dtype="<i2").reshape(180*48000,2)
            roll = np.zeros_like(buf)
            for j,second in enumerate([174,76,97,174,105,76,149,174]):
                tail = master[second*48000:(second+6)*48000].astype(float)
                tail = tail.reshape(6*sr,2,2).mean(axis=1)/32768
                tail *= min(9,.093/max(1e-6,np.mean(tail**2)**.5),.85/max(1e-6,np.max(abs(tail))))
                ramp = np.linspace(0,1,sr//14)[:,None]
                tail[:len(ramp)] *= ramp
                tail[-len(ramp):] *= ramp[::-1]
                roll[j*sr*6:(j+1)*sr*6] = tail
            buf = .40*buf+.73*roll
        loops.append(np.round(buf*32767).astype("<i2"))
        print(source.stem, start, "RMS", round(np.mean(buf**2)**.5,4))
    with a.output.open("wb") as f:
        for buf in loops:
            f.write(buf.tobytes())


if __name__ == "__main__":
    main()
