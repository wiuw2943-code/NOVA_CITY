#!/usr/bin/env python3
"""0.9.5 multi-touch mirror test — BOTH orders + third finger + handover.

Mirrors the shipped logic:
- JoystickView (0.9.5): ACTION_DOWN claims; ACTION_POINTER_DOWN claims too
  when the joystick is free (the 0.9.5 fix for "look first -> cannot walk");
  MOVE self-heals by adopting a pointer inside the joystick bounds;
  POINTER_UP of our pointer releases; extra fingers refused while owned.
- MainActivity.dispatchTouchEvent look-drag (0.9.4): pointer on empty screen
  becomes look pointer by ID; MOVE deltas accumulate; release hands over to
  another still-down empty-screen pointer; MOVE self-heal adoption.
- Buttons: ACTION_DOWN or ACTION_POINTER_DOWN both register.

Repros:
  (A) joystick first, then look   -> both work (0.9.3/0.9.4 fix)
  (B) look first, then joystick   -> both work (0.9.5 fix, user repro:
      "我在右屏幕转动视角的时候是无法走路的")
  (C) third finger on a button while both are active -> button registers
  (D) handover: look finger lifts, another empty-screen finger still down
      -> look continues on the other finger; joystick lift -> dx/dy zero

Run: python3 tools/test_multitouch_095.py
"""
import sys

fails = 0
def check(cond, msg):
    global fails
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond: fails += 1

# Screen zones (window coords, 2340x1080 landscape like JER-AN20)
JOY = (24, 850, 200, 1026)
FIRE = (1900, 700, 2100, 900)
def in_rect(x, y, r): return r[0] <= x <= r[2] and r[1] <= y <= r[3]
def on_control(x, y): return in_rect(x, y, JOY) or in_rect(x, y, FIRE)

class Joystick:
    """Mirror of JoystickView.onTouchEvent (0.9.5)."""
    def __init__(self): self.joy_id = -1; self.dx = 0.0; self.dy = 0.0
    def down(self, pid, x, y, pointer_down=False):
        if not in_rect(x, y, JOY): return False
        if pointer_down:
            if self.joy_id >= 0: return False      # extra finger refused
            self.joy_id = pid; self._update(x, y); return True
        self.joy_id = pid; self._update(x, y); return True
    def move(self, pointers):  # pointers: {pid:(x,y)}
        if self.joy_id < 0:
            for pid, (x, y) in pointers.items():   # self-heal adoption
                if in_rect(x, y, JOY): self.joy_id = pid; break
            if self.joy_id < 0: return False
        if self.joy_id not in pointers: return False
        self._update(*pointers[self.joy_id]); return True
    def up(self, pid):
        if pid == self.joy_id: self.joy_id = -1; self.dx = 0.0; self.dy = 0.0
    def _update(self, x, y):
        cx, cy = (JOY[0]+JOY[2])/2, (JOY[1]+JOY[3])/2
        R = (JOY[2]-JOY[0])/2
        ddx, ddy = (x-cx)/R, (y-cy)/R
        l = (ddx*ddx+ddy*ddy)**0.5
        if l > 1: ddx, ddy = ddx/l, ddy/l
        if (ddx*ddx+ddy*ddy)**0.5 < 0.08: ddx = ddy = 0.0
        self.dx, self.dy = ddx, ddy

class Look:
    """Mirror of MainActivity look-drag in dispatchTouchEvent (0.9.4)."""
    def __init__(self): self.look_id = -1; self.last = None; self.acc_x = 0.0; self.acc_y = 0.0
    def down(self, pid, x, y):
        if on_control(x, y): return False
        if self.look_id < 0: self.look_id = pid; self.last = (x, y); return True
        return False
    def move(self, pointers):
        if self.look_id < 0:  # self-heal: adopt empty-screen pointer
            for pid, (x, y) in pointers.items():
                if not on_control(x, y): self.look_id = pid; self.last = (x, y); break
            if self.look_id < 0: return False
        if self.look_id not in pointers: return False
        x, y = pointers[self.look_id]
        self.acc_x += x - self.last[0]; self.acc_y += y - self.last[1]
        self.last = (x, y); return True
    def up(self, pid, pointers):
        if pid == self.look_id:
            self.look_id = -1; self.last = None
            for p2, (x, y) in pointers.items():  # handover
                if p2 != pid and not on_control(x, y):
                    self.look_id = p2; self.last = (x, y); break

def button_down(x, y): return in_rect(x, y, FIRE)

# ---- (B) look first, then joystick (the 0.9.5 user repro) ----
joy, look = Joystick(), Look()
check(look.down(0, 1500, 400), "B: look finger claims empty screen")
check(joy.down(1, 112, 900, pointer_down=True), "B: joystick claims POINTER_DOWN while look active")
pts = {0: (1600, 420), 1: (112, 870)}  # look drags right, joystick pushed up
check(look.move(pts), "B: look MOVE processed")
check(joy.move(pts), "B: joystick MOVE processed")
check(look.acc_x > 50, "B: camera actually rotated (acc_x>50)")
check(joy.dy < -0.3, "B: player actually walks forward (dy<-0.3)")

# ---- (A) joystick first, then look ----
joy, look = Joystick(), Look()
check(joy.down(0, 112, 900), "A: joystick claims first pointer")
check(look.down(1, 1500, 400), "A: look claims second pointer on empty screen")
pts = {0: (140, 880), 1: (1580, 430)}
check(joy.move(pts) and look.move(pts), "A: both MOVEs processed")
check(joy.dx > 0.1 and look.acc_x > 50, "A: walking + rotating simultaneously")

# ---- (C) third finger on button while both active ----
check(button_down(2000, 800), "C: fire button registers as third finger")
check(joy.joy_id == 0 and look.look_id == 1, "C: joystick/look pointers undisturbed")

# ---- (D) handover + release ----
joy, look = Joystick(), Look()
look.down(0, 1500, 400); look.down(2, 1200, 300)  # second empty-screen finger ignored (look owned)
joy.down(1, 112, 900, pointer_down=True)
pts = {1: (112, 880), 2: (1250, 310)}
look.up(0, pts)
check(look.look_id == 2, "D: look hands over to remaining empty-screen finger")
check(look.move(pts), "D: look continues after handover")
joy.up(1)
check(joy.joy_id == -1 and joy.dx == 0 and joy.dy == 0, "D: joystick release zeroes output")

# ---- (E) self-heal: joystick MOVE without any DOWN (missed POINTER_DOWN) ----
joy = Joystick()
check(joy.move({5: (112, 870)}), "E: joystick self-heals from MOVE inside bounds")
check(joy.joy_id == 5 and joy.dy < -0.3, "E: self-healed joystick drives movement")

print("RESULT:", "ALL PASS" if fails == 0 else f"{fails} FAILURES")
sys.exit(1 if fails else 0)
