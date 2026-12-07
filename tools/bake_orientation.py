#!/usr/bin/env python3
"""Bake the TV announcer onto the tutorial timeline with the existing eSpeak NG voice backend."""
from array import array
import ctypes as c
from ctypes.util import find_library
from pathlib import Path
import re
import sys
import wave

root = Path(__file__).resolve().parents[1]
timeline = re.search(r'tutorialBeats\{([^}]+)', (root/'src/ui.hpp').read_text()).group(1)
cuts = [float(n) for n in timeline.split(',')]
script = [
    ("Welcome to Window Diary. Pack your belongings, choose a sentence, and keep Eli Mercer on his feet.", "Release or escape will do. On death row, make sure you leave before your appointment."),
    ("Every dot belongs to a person or an object. Hover to look. Click to keep the menu open.", "Try the sink, the table, or the locker. Eli will handle the walking."),
    ("Give Eli another task while he's busy to queue it. His dot lets you cancel.", "Lights out helps him sleep. Give the radio a rest. Even our disc jockey needs a break."),
    ("Read the paper on the wall. The door tells you which places are open.", "Watch the evening notice. Even free time has office hours."),
    ("Join the canteen line. Pick a meal, soup, and dessert, then choose a table.", "Takeaway can go to your locker, or you can carry it yourself."),
    ("Start a conversation from a person's dot and pick a topic. Someone short of supplies may bring you a trade.", "Accept, decline, or move items and credits on the trade table. If someone asks for quiet, give them space."),
    ("An officer brings tomorrow's work form. Compare duties, file your choices, then check the evening decision.", "Watch for renovation shifts. Finish one to receive the changed part of the map."),
    ("Follow the officer to your shift. Each workshop has its own task.", "Pay depends on finished work. Leaving early costs trust. For urgent care, call from the door."),
    ("Choose delivery or carry at the shop. A work crew installs upgrades.", "Open Move items in the locker and drag across. Hold Shift for a stack. Even our cupboards have limits."),
    ("Check the wall timetable for routine infirmary hours. In an emergency, call from the door.", "Read the diagnosis in the locker. Rest, water, food, and company all matter."),
    ("Stock sometimes goes missing. Getting caught can cost you privileges or time.", "Ask a resident if they're interested in a group bid. They may want proof first."),
    ("Start an operation at the locker. You get one trip a day. Use W A S D to walk and Shift to run.", "Green means clear. Amber means footsteps. Red means someone's seen you. Look for a door or leave before a check."),
    ("At the gym, wait for your station. Training builds strength and endurance. It helps you recover faster and carry more.", "Watch for cameras and hazards. The map in the locker records the corridors you've explored."),
    ("Use the operation board to send teammate orders and ship supplies. Their replies arrive while time runs.", "Choose who joins the final trip. For looting, set the percentage cuts before you launch."),
    ("Right drag to look. Scroll to zoom. Press Space to pause and F eight for music.", "Keep an eye on the timetable, and good luck, Eli. Maybe tomorrow you'll get the good spoon."),
]
assert len(cuts) == len(script)+1
lib = c.CDLL(find_library('espeak-ng'))
callback = c.CFUNCTYPE(c.c_int, c.POINTER(c.c_short), c.c_int, c.c_void_p)
lib.espeak_SetSynthCallback.argtypes = [callback]
lib.espeak_Synth.argtypes = [c.c_void_p,c.c_size_t,c.c_uint,c.c_int,c.c_uint,c.c_uint,c.c_void_p,c.c_void_p]
rate = lib.espeak_Initialize(2,0,None,0)
assert rate == 22050
clip = array('h')

@callback
def receive(samples, count, events):
    if samples and count:
        clip.frombytes(c.string_at(samples, count*2))
    return 0

lib.espeak_SetSynthCallback(receive)
assert lib.espeak_SetVoiceByName(b'en-us+m2') == 0
lib.espeak_SetParameter(3,44,0)
tape = array('h',[0])*round(cuts[-1]*rate)
for chapter, lines in enumerate(script):
    half = (cuts[chapter+1]-cuts[chapter])/2
    for which, line in enumerate(lines):
        speed = 157
        data = line.encode()+b'\0'
        while True:
            del clip[:]
            lib.espeak_SetParameter(1,speed,0)
            assert lib.espeak_Synth(data,len(data),0,1,0,1,None,None)==0
            lib.espeak_Synchronize()
            if len(clip) <= (half-.30)*rate:
                break
            speed += 8
            if speed > 255:
                raise ValueError(line)
        start = round((cuts[chapter]+half*which+.12)*rate)
        tape[start:start+len(clip)] = clip
if sys.byteorder != 'little':
    tape.byteswap()
with wave.open(str(root/'assets/tutorial.wav'),'wb') as output:
    output.setparams((1,2,rate,0,'NONE','not compressed'))
    output.writeframes(tape.tobytes())
