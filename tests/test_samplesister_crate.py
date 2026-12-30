"""Local Linux smoke test. Pass a portable TapeSister executable as argv[1].
This uses an isolated profile, dummy device and a temporary test impulse.
"""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time
import wave


def wait_for(find, player, seconds=40):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        result = find()
        if result:
            return result
        if player.poll() is not None:
            raise RuntimeError("TapeSister exited before responding")
        time.sleep(.08)
    raise RuntimeError("Timed out waiting for TapeSister")


def main(program):
    with tempfile.TemporaryDirectory(prefix="crate smoke ") as home:
        path = Path(home)
        env = dict(os.environ, XDG_DATA_HOME=home, XDG_CONFIG_HOME=home, HOME=home,
                   SDL_RENDER_DRIVER="software", SDL_AUDIODRIVER="dummy",
                   SDL_VIDEODRIVER="dummy", SAMPLESISTER_LAUNCH="test")
        env.pop("SAMPLESISTER_PREVIEW", None)
        env.pop("TAPESISTER_CONFIG", None)
        player = subprocess.Popen([str(program)], cwd=program.parent, env=env)
        try:
            bridge = path / "SampleSister" / "Bridge"
            ready = wait_for(lambda: next(bridge.glob("*.ready"), None), player)
            magic, serial, pid, launch, _ = ready.read_text().splitlines()
            assert magic == "SSCRATE1" and int(pid) == player.pid and launch == "test"
            inbox = ready.with_suffix(".in")

            def send(n, broken=False, generation=serial, ttl=15):
                inbox.mkdir()
                for k in range(n):
                    target = inbox / ("%04d.wav" % k)
                    if broken and k == n-1:
                        target.write_bytes(b"broken")
                    else:
                        with wave.open(str(target), "wb") as w:
                            w.setparams((1, 2, 22050, 0, "NONE", "NONE"))
                            w.writeframes(b"\x00\x01" + b"\x00\x00"*255)
                pending = inbox / "pending"
                message = f"SSCRATE1 {generation} {n} {int(time.time())+ttl}\n"
                pending.write_bytes((message + "Test pulse\n"*n).encode())
                pending.rename(inbox / "request")
                wait_for((inbox / "reply").is_file, player)
                reply = (inbox / "reply").read_text().splitlines()
                shutil.rmtree(inbox)
                return reply

            assert send(2, broken=True)[0] == "ERR"
            assert send(1, generation=str(int(serial)+1))[0] == "ERR"
            assert send(1, ttl=-1)[0] == "ERR"
            records = send(18)
            assert records[0] == "OK" and len(records) == 19
            records += send(1)[1:]
            locations = [tuple(map(int, row.split())) for row in records[1:]]
            assert [(p, s) for p, s, ident in locations] == [
                (i//16 + 1, i%16 + 1) for i in range(19)]
            assert len({ident for p, s, ident in locations if ident}) == 19
            print("Crate receiver tests passed")
        finally:
            player.terminate()
            try:
                player.wait(6)
            except subprocess.TimeoutExpired:
                player.kill()
                player.wait()


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
