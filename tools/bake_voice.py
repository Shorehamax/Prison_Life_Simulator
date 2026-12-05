#!/usr/bin/env python3
"""Render the placeholder English voices to a portable PCM bank with eSpeak NG 1.52."""
import argparse
from array import array
import ctypes as c
from ctypes.util import find_library
from pathlib import Path
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("assets", type=Path)
args = parser.parse_args()
library = c.CDLL(find_library("espeak-ng") or "libespeak-ng.so.1")
callback_type = c.CFUNCTYPE(c.c_int, c.POINTER(c.c_short), c.c_int, c.c_void_p)
library.espeak_Initialize.argtypes = [c.c_int, c.c_int, c.c_char_p, c.c_int]
library.espeak_SetSynthCallback.argtypes = [callback_type]
library.espeak_SetVoiceByName.argtypes = [c.c_char_p]
library.espeak_SetParameter.argtypes = [c.c_int, c.c_int, c.c_int]
library.espeak_Synth.argtypes = [c.c_void_p, c.c_size_t, c.c_uint, c.c_int, c.c_uint,
                               c.c_uint, c.c_void_p, c.c_void_p]
sample_rate = library.espeak_Initialize(2, 0, None, 0)
if sample_rate != 22050:
    raise RuntimeError(f"Expected 22050 Hz from eSpeak NG. Got {sample_rate}.")
clip = array("h")


@callback_type
def receive(samples, count, _events):
    if samples and count:
        clip.frombytes(c.string_at(samples, count * c.sizeof(c.c_short)))
    return 0


library.espeak_SetSynthCallback(receive)
with (args.assets / "voice.pcm").open("wb") as pcm, (args.assets / "voice.txt").open("w", encoding="ascii", newline="\n") as index:
    print(sample_rate, file=index)
    offset = 0
    rows = (args.assets / "dialogue.txt").read_text(encoding="ascii").splitlines()
    need_rows = [row.split("|")[1:] for row in (args.assets / "needs.txt").read_text().splitlines() if row and not row.startswith("#")]
    for need, fragments in enumerate(need_rows):
        for part, words in enumerate(fragments):
            rows.append(f"need{need}_{part}|prompt|life|any|ordinary|{words}")
    expanded = [row.split("|")[1:] for row in (args.assets / "voices-life.txt").read_text().splitlines()
                if row and not row.startswith("#")]
    for need, variants in enumerate(expanded):
        for part, words in enumerate(variants):
            tone = "ordinary" if part < 4 else "discouraged" if part < 8 else "distressed"
            rows.append(f"life{need}_{part}|prompt|life|any|{tone}|{words}")
    extra = [row.split("|")[1:] for row in (args.assets / "voices-more.txt").read_text().splitlines()
             if row and not row.startswith("#")]
    for need, variants in enumerate(extra):
        for part, words in enumerate(variants):
            tone = "ordinary" if part < 4 else "discouraged" if part < 8 else "distressed"
            rows.append(f"life{need}_{12+part}|prompt|life|any|{tone}|{words}")
    contexts = [row for row in (args.assets / "context.txt").read_text().splitlines() if row and not row.startswith("#")]
    rows.extend(f"context{i}|prompt|life|any|ordinary|{words}" for i, words in enumerate(contexts))
    for raw in (args.assets / "enterprise.txt").read_text().splitlines():
        if not raw or raw.startswith("#"):
            continue
        topic, *variants = raw.split("|")
        if topic.startswith(("doctor_", "notice_", "diet_")):
            continue
        tone = "distressed" if topic.startswith("crisis") else "discouraged" if topic.startswith("low") else "ordinary"
        rows.extend(f"e9_{topic}_{i}|reaction|{topic}|any|{tone}|{words}" for i, words in enumerate(variants))
    for row in rows:
        if not row or row.startswith("#"):
            continue
        key, channel, subject, condition, tone, words = row.split("|")
        if channel == "report" or words.startswith("["):
            continue
        doctor = channel == "staff"
        if library.espeak_SetVoiceByName(b"en-us+f3" if doctor else b"en+m3"):
            raise RuntimeError(f"Could not open the voice for {key}.")
        library.espeak_SetParameter(1, 160 if doctor else 149, 0)
        library.espeak_SetParameter(2, 86, 0)
        library.espeak_SetParameter(3, 47 if doctor else 38, 0)
        library.espeak_SetParameter(4, 39 if tone in ("discouraged", "distressed", "desperate") else 48, 0)
        line = c.create_string_buffer(words.encode("utf-8"))
        clip = array("h")
        if library.espeak_Synth(line, len(line), 0, 1, 0, 1, None, None):
            raise RuntimeError(f"Synthesis failed for {key}.")
        if not clip:
            raise RuntimeError(f"Synthesis returned no samples for {key}.")
        print(key, offset, len(clip), file=index)
        offset += len(clip)
        if sys.byteorder != "little":
            clip.byteswap()
        clip.tofile(pcm)
library.espeak_Terminate()
