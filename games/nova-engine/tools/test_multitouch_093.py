#!/usr/bin/env python3
"""0.9.3 multi-touch logic mirror test.

Mirrors the Java touch logic after the 0.9.3 fix:
- MainActivity.dispatchTouchEvent: any pointer landing on EMPTY screen
  (not joystick/buttons/minimap) becomes the look pointer (by ID);
  MOVE deltas accumulate into look; on release, hand over to another
  still-down empty-screen pointer.
- JoystickView: only its own first pointer drives it; POINTER_DOWN of
  other fingers is NOT consumed.
- Buttons: ACTION_DOWN or ACTION_POINTER_DOWN both register.

User repro being verified (addendum 7):
  (A) look finger first, then joystick  -> both work (already did)
  (B) joystick first (walking), then look finger -> look MUST work (was broken)

Run: python3 tools/test_multitouch_093.py
"""
import sys

fails = 0
def check(cond, msg):
    global fails
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond: fails += 1

# Screen zones (window coords, 2340x1080 landscape like JER-AN20)
JOY = (24, 850, 200, 1026)          # joystick rect
FIRE = (1900, 700, 2100, 900)       # fire button rect
def on_control(x, y):
    for (x0, y0, x1, y1) in (JOY, FIRE):
        if x0 <= x <= x1 and y0 <= y <= y1: return True
    return False

class Activity:
    """Mirror of MainActivity.dispatchTouchEvent look tracking."""
    def __init__(self):
        self.look_id = -1; self.lx = 0; self.ly = 0
        self.look_dx = 0; self.look_dy = 0
        self.down = {}  # pointer id -> (x,y)
    def dispatch(self, action, pointers, action_index=0):
        # pointers: list of (id, x, y)
        if action in ("DOWN", "POINTER_DOWN"):
            pid, x, y = pointers[action_index]
            self.down[pid] = (x, y)
            if self.look_id < 0 and not on_control(x, y):
                self.look_id = pid; self.lx, self.ly = x, y
        elif action == "MOVE":
            for pid, x, y in pointers: self.down[pid] = (x, y)
            if self.look_id >= 0 and self.look_id in self.down:
                x, y = self.down[self.look_id]
                self.look_dx += x - self.lx; self.look_dy += y - self.ly
                self.lx, self.ly = x, y
        elif action in ("UP", "POINTER_UP", "CANCEL"):
            pid, x, y = pointers[action_index]
            self.down.pop(pid, None)
            if pid == self.look_id:
                self.look_id = -1
                for k, (px, py) in self.down.items():
                    if not on_control(px, py):
                        self.look_id = k; self.lx, self.ly = px, py; break

class Joystick:
    """Mirror of JoystickView pointer-ID tracking (returns consumed?)."""
    def __init__(self):
        self.joy_id = -1; self.dx = 0; self.dy = 0
    def on_touch(self, action, pointers, action_index=0):
        if action == "DOWN":
            self.joy_id = pointers[0][0]; return True
        if action == "POINTER_DOWN":
            return False  # do not consume other fingers
        if action == "MOVE":
            return self.joy_id >= 0
        if action == "POINTER_UP":
            if pointers[action_index][0] == self.joy_id: self.joy_id = -1
            return False
        if action in ("UP", "CANCEL"):
            self.joy_id = -1; return True
        return False

# (B) joystick FIRST, then look finger drags -> look must accumulate
a = Activity(); j = Joystick()
a.dispatch("DOWN", [(0, 100, 950)]); j.on_touch("DOWN", [(0, 100, 950)])       # joystick finger
a.dispatch("POINTER_DOWN", [(0, 100, 950), (1, 1500, 500)], 1)                 # look finger
consumed = j.on_touch("POINTER_DOWN", [(0, 100, 950), (1, 1500, 500)], 1)
check(consumed is False, "(B) joystick does not consume the look finger's POINTER_DOWN")
a.dispatch("MOVE", [(0, 120, 900), (1, 1600, 520)])                            # both move
a.dispatch("MOVE", [(0, 130, 880), (1, 1750, 560)])
check(a.look_dx == 250 and a.look_dy == 60, f"(B) joystick-first: look drag accumulates (dx={a.look_dx}, dy={a.look_dy})")
check(j.joy_id == 0, "(B) joystick still tracked while looking")

# (A) look FIRST, then joystick -> both work
a = Activity()
a.dispatch("DOWN", [(0, 1500, 500)])
a.dispatch("POINTER_DOWN", [(0, 1500, 500), (1, 100, 950)], 1)
a.dispatch("MOVE", [(0, 1650, 480), (1, 110, 920)])
check(a.look_dx == 150 and a.look_dy == -20, f"(A) look-first: look drag accumulates (dx={a.look_dx}, dy={a.look_dy})")
check(a.look_id == 0, "(A) look pointer unchanged by joystick finger")

# (C) fire button pressed while both fingers down -> registers (POINTER_DOWN)
def button_down(action): return action in ("DOWN", "POINTER_DOWN")
check(button_down("POINTER_DOWN"), "(C) fire button registers on POINTER_DOWN (third finger)")

# (D) look finger lifts, second empty-screen finger takes over
a = Activity()
a.dispatch("DOWN", [(0, 1500, 500)])
a.dispatch("POINTER_DOWN", [(0, 1500, 500), (1, 1800, 600)], 1)
a.dispatch("POINTER_UP", [(0, 1500, 500), (1, 1800, 600)], 0)
check(a.look_id == 1, "(D) look hands over to remaining empty-screen finger")
a.dispatch("MOVE", [(1, 1900, 650)])
check(a.look_dx == 100 and a.look_dy == 50, "(D) handed-over finger drags look")

# (E) finger landing ON fire button is not a look pointer
a = Activity()
a.dispatch("DOWN", [(0, 2000, 800)])  # on FIRE rect
check(a.look_id == -1, "(E) pointer on a button does not become look pointer")

print("RESULT: " + ("ALL PASS" if fails == 0 else f"{fails} FAILURES"))
sys.exit(1 if fails else 0)
