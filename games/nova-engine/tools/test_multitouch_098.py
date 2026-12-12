#!/usr/bin/env python3
"""0.9.8 P0 touch/gyro mirror test.

Device repros on 0.9.7 (JER-AN20):
  (1) Walk forward -> camera auto-pitches up ("龙抬头").
  (2) While walking, view cannot rotate; while rotating, cannot walk.

Root cause mirrored here: joystick thumb pushes UP past the joystick view's
top edge -> onControlRaw() said "not on a control" -> MOVE self-heal adopted
THE JOYSTICK POINTER as the look pointer -> forward push (dy<0) drove
fpPitch up, and the real look finger was ignored.

0.9.8 fixes mirrored:
  - adoptLook never adopts the joystick pointer ID, nor pointers inside the
    inflated joystick area; a look pointer inside that area is dropped.
  - JoystickView never claims/self-heals the look pointer ID.
  - Gyro aiming pauses while a touch-look drag is active; deadzone 0.05.
  - Sustained forward input with no look input keeps pitch constant.

Run: python3 tools/test_multitouch_098.py
"""
fails = 0
def check(cond, msg):
    global fails
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond: fails += 1

JOY = (100, 800, 200, 200)  # x, y, w, h on screen (raw coords)
MARGIN = 90

def in_joy_area(x, y):
    return JOY[0]-MARGIN <= x <= JOY[0]+JOY[2]+MARGIN and JOY[1]-MARGIN <= y <= JOY[1]+JOY[3]+MARGIN

def on_control(x, y):  # joystick rect only (buttons omitted in mirror)
    return JOY[0] <= x <= JOY[0]+JOY[2] and JOY[1] <= y <= JOY[1]+JOY[3]

class Sim:
    """Mirrors MainActivity.dispatchTouchEvent (0.9.8) + JoystickView."""
    def __init__(self):
        self.look_id = -1; self.look_lx = self.look_ly = 0
        self.joy_id = -1; self.joy_dx = self.joy_dy = 0.0
        self.pitch = 0.0; self.yaw = 0.0
    def adopt_look(self, pointers, skip_id=None):
        for pid, (x, y) in pointers.items():
            if pid == skip_id or pid == self.joy_id: continue
            if not on_control(x, y) and not in_joy_area(x, y):
                self.look_id = pid; self.look_lx, self.look_ly = x, y; return
        self.look_id = -1
    def down(self, pid, x, y, pointers):
        pointers[pid] = (x, y)
        if on_control(x, y) and self.joy_id < 0 and pid != self.look_id:
            self.joy_id = pid; self._joy_update(x, y)
        elif self.look_id < 0 and not on_control(x, y) and not in_joy_area(x, y):
            self.look_id = pid; self.look_lx, self.look_ly = x, y
    def _joy_update(self, x, y):
        cx, cy = JOY[0]+JOY[2]/2, JOY[1]+JOY[3]/2
        self.joy_dx = max(-1, min(1, (x-cx)/(JOY[2]/2)))
        self.joy_dy = max(-1, min(1, (y-cy)/(JOY[3]/2)))
    def move(self, pointers):
        # joystick self-heal (skips look finger)
        if self.joy_id < 0:
            for pid, (x, y) in pointers.items():
                if pid == self.look_id: continue
                if on_control(x, y): self.joy_id = pid; break
        if self.joy_id in pointers: self._joy_update(*pointers[self.joy_id])
        # look
        if self.look_id in pointers and in_joy_area(*pointers[self.look_id]):
            self.look_id = -1
        if self.look_id not in pointers:
            self.adopt_look(pointers)
        if self.look_id in pointers:
            x, y = pointers[self.look_id]
            dx, dy = x-self.look_lx, y-self.look_ly
            self.yaw -= dx*0.0042; self.pitch -= dy*0.0042
            self.look_lx, self.look_ly = x, y
    def up(self, pid, pointers):
        pointers.pop(pid, None)
        if pid == self.joy_id: self.joy_id = -1; self.joy_dx = self.joy_dy = 0.0
        if pid == self.look_id: self.adopt_look(pointers)

# (A) THE 龙抬头 repro: joystick first, thumb pushes up BEYOND joystick top edge
s = Sim(); ptrs = {}
s.down(0, 200, 900, ptrs)                    # thumb on joystick centre
for i in range(30):                          # push up past the top edge (y 800 -> 660)
    ptrs[0] = (200, 900 - i*8)
    s.move(ptrs)
check(s.look_id == -1, "A: joystick thumb overshoot is NOT adopted as look pointer")
check(abs(s.pitch) < 1e-9, "A: walking forward does not pitch the camera (no 龙抬头)")
check(s.joy_dy < -0.9, "A: joystick still reports full forward")

# (B) joystick first, then look finger on right side -> both work
s.down(1, 1500, 500, ptrs)
for i in range(10):
    ptrs[1] = (1500 + i*10, 500)
    s.move(ptrs)
check(s.look_id == 1 and s.yaw < -0.3, "B: look finger rotates view while walking")
check(s.joy_id == 0 and s.joy_dy < -0.9, "B: walking continues while looking")

# (C) look first, then joystick -> both work (mirror order)
s2 = Sim(); p2 = {}
s2.down(0, 1500, 500, p2)
s2.down(1, 200, 900, p2)
p2[1] = (200, 820); p2[0] = (1600, 480); s2.move(p2)
check(s2.joy_id == 1 and s2.joy_dy < 0, "C: joystick works after look finger down first")
check(s2.look_id == 0 and abs(s2.pitch) > 0.01, "C: look works after joystick down second")

# (D) look finger drifts over joystick area -> dropped, joystick not stolen
p2[0] = (200, 900); s2.move(p2)
check(s2.look_id == -1, "D: look pointer inside joystick area is dropped")
check(s2.joy_id == 1, "D: joystick pointer unchanged")

# (E) gyro pitch stability mirror (Engine::gyro 0.9.8): deadzone 0.05,
#     touch-look active -> no integration; signs pitchRate=-gy, yawRate=-gx
def gyro_step(pitch, yaw, gx, gy, dt, touch_look):
    if touch_look: return pitch, yaw
    dz = lambda v: 0.0 if abs(v) < 0.05 else v
    yaw -= (-dz(gx))*dt*1.0
    pitch += (-dz(gy))*dt*1.0
    return pitch, yaw
p, y = 0.0, 0.0
for _ in range(600):  # 10s of hand tremor below deadzone
    p, y = gyro_step(p, y, 0.03, -0.04, 1/60, False)
check(p == 0.0 and y == 0.0, "E: sub-deadzone gyro tremor does not drift pitch/yaw")
p2v, _ = gyro_step(0.0, 0.0, 0.0, -0.5, 1/60, True)
check(p2v == 0.0, "E: gyro paused while touch-looking (no fighting)")
p3, _ = gyro_step(0.0, 0.0, 0.0, -0.5, 1/60, False)
check(p3 > 0, "E: tilt up (gy<0) still pitches up (0.8.1 sign kept)")

print("RESULT:", "ALL PASS" if fails == 0 else f"{fails} FAILURES")
raise SystemExit(1 if fails else 0)
