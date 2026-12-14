"""Route the game's stalled Wine format test to the actual playback monitor."""
import json
import os
from pathlib import Path
import subprocess
import sys
import time


def candidate(output):
    props = output.get("properties", {})
    if not (output.get("source") == 4294967295
            and props.get("application.name") == "SpaceGiraffePC.exe"
            and props.get("media.name") == "format test stream"
            and props.get("target.object") == "frame-speaker-eq-sink"):
        return False
    pid = str(props.get("application.process.id", ""))
    if not pid.isdecimal():
        return False
    try:
        arg = Path(f"/proc/{pid}/cmdline").read_bytes().split(b"\0")[0]
    except OSError:
        return False
    game = Path(__file__).resolve().with_name("SpaceGiraffePC.exe")
    return arg.strip(b'"').replace(b"\\", b"/").lower() == b"z:" + os.fsencode(game).lower()


def main(launcher, monitor):
    if monitor == "frame-speaker-eq-sink.monitor":
        return
    until = time.monotonic() + 18
    waiting = {}
    while time.monotonic() < until and Path(f"/proc/{int(launcher)}").exists():
        time.sleep(.25)
        outputs = json.loads(subprocess.check_output(
            ["pactl", "-f", "json", "list", "source-outputs"], timeout=2))
        for output in outputs:
            if not candidate(output):
                continue
            idx = str(int(output["index"]))
            if time.monotonic() - waiting.setdefault(idx, time.monotonic()) < .6:
                continue
            print("Routing format test", idx, "to", monitor)
            subprocess.run(["pactl", "move-source-output", idx, monitor], timeout=2, check=True)
            return


if __name__ == "__main__":
    main(*sys.argv[1:])
