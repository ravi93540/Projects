#!/usr/bin/env python3
"""Live microphone -> siren_detect (macOS / Linux / Windows). No ffmpeg or numpy needed.

    python3 -m venv .venv && source .venv/bin/activate && pip install sounddevice
    python scripts/live_mic.py [path/to/siren_detect] [--debug] [--save session.wav]

--save writes everything the microphone heard to a 16 kHz mono WAV, so a run can be
replayed later:   ./build/siren_detect session.wav --debug
"""
import subprocess
import sys
import wave

try:
    import sounddevice as sd
except ImportError:
    sys.exit("Missing dependency. Run:  pip install sounddevice  (inside a virtual environment)")

RATE = 16000
binary = "build/siren_detect"
extra = []
save_path = None

argv = sys.argv[1:]
i = 0
while i < len(argv):
    a = argv[i]
    if a == "--save" and i + 1 < len(argv):
        save_path = argv[i + 1]
        i += 2
        continue
    if a.startswith("--"):
        extra.append(a)
    else:
        binary = a
    i += 1

wav = None
if save_path:
    wav = wave.open(save_path, "wb")
    wav.setnchannels(1)
    wav.setsampwidth(2)
    wav.setframerate(RATE)

proc = subprocess.Popen([binary, "--stdin"] + extra, stdin=subprocess.PIPE)


def on_audio(indata, frames, time, status):
    if status:
        print(status, file=sys.stderr)
    data = bytes(indata)
    if wav is not None:
        wav.writeframes(data)
    try:
        proc.stdin.write(data)
        proc.stdin.flush()
    except (BrokenPipeError, ValueError):
        raise sd.CallbackStop


print("Listening on the default microphone... Ctrl-C to stop", file=sys.stderr)
try:
    with sd.RawInputStream(samplerate=RATE, channels=1, dtype="int16", callback=on_audio):
        while proc.poll() is None:
            sd.sleep(200)
except KeyboardInterrupt:
    pass
finally:
    try:
        proc.stdin.close()
    except Exception:
        pass
    proc.wait()
    if wav is not None:
        wav.close()
        print(f"Saved audio to {save_path}", file=sys.stderr)
