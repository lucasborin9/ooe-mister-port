#!/usr/bin/env python3
"""Steers the game under qemu step by step, to look at a menu before pressing the next button. In the build container:
  drive.py start NAME [SAVE|-] [ENV=value ...]   starts it (fixed clock, software renderer) and stops it at once
  drive.py step NAME TOKEN...                    lets it run through the tokens, then stops it and makes /tmp/feat-NAME/sheet.png
  drive.py end NAME                              ends it
Tokens: A or A*30 (a button, held 6 or 30 frames, then 20 more pass), T100/90*6 (touch), w120 (wait 120 frames),
s (a picture of this moment on the sheet), S10x60 (10 pictures, 60 frames apart). The last moment is always on it.
A stopped game loses nothing: its clock counts frames. Everything pressed is in /tmp/feat-NAME/keys.inputs, which plays the
run again (NITROSDK_PC_AUTOPRESS=@file) with the same save, for menu_run.sh. HOST, MODULE and EVERY (20) may be set.
The pictures hold game graphics: never into the repo."""
import glob, os, re, shutil, signal, subprocess, sys, time

ROM = '/src/Roms/Castlevania - Order of Ecclesia (USA) (En,Fr).nds'
HERE = os.path.dirname(os.path.abspath(__file__))
cmd, name = sys.argv[1], sys.argv[2]
d = '/tmp/feat-' + name
EVERY = int(os.environ.get('EVERY', 20))


def last(d):
    """The last picture that is complete: the one before the newest."""
    f = sorted(glob.glob(d + '/shots/*.bmp'))
    return (int(f[-2][-9:-4]), f[-2]) if len(f) > 1 else (0, None)


def alive(pid):
    try:
        return open('/proc/%d/stat' % pid).read().rsplit(')', 1)[1].split()[0] != 'Z'
    except OSError:
        return False


if cmd == 'start':
    save = sys.argv[3] if len(sys.argv) > 3 else '-'
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d + '/shots')
    os.symlink(ROM, d + '/game.nds')
    if save != '-':
        shutil.copy(save, d + '/game.sav')
        shutil.copy(save, d + '/start.sav')
    open(d + '/ctl', 'w').close()
    env = dict(os.environ, LD_LIBRARY_PATH='/src/armhf-prefix/lib', NITROSDK_PC_HEADLESS='1', SDL_AUDIODRIVER='dummy',
               SDL_VIDEODRIVER='dummy', NITROSDK_PC_INTERPOLATE='off', NITROSDK_PC_FIXED_TIME='12:00',
               NITROSDK_PC_UNPACED='1', NITROSDK_PC_CONTROL=d + '/ctl', NITROSDK_PC_INPUT_LOG=d + '/keys.inputs',
               NITROSDK_PC_SCREENSHOTS=d + '/shots', NITROSDK_PC_SCREENSHOT_EVERY=str(EVERY),
               NITROSDK_PC_SCREENSHOT_SIZE='ds', NITROSDK_PC_DRAW_SHOTS_ONLY='1', NITROSDK_PC_SPIN_GIVE_UP='500',
               XDG_CONFIG_HOME=d, XDG_STATE_HOME=d)
    env.update(a.split('=', 1) for a in sys.argv[4:])
    p = subprocess.Popen(['qemu-arm', '-cpu', 'cortex-a9', '-L', '/usr/arm-linux-gnueabihf',
                          os.environ.get('HOST', '/src/nsp-armhf'), os.environ.get('MODULE', '/src/ooe_module.so'),
                          'game.nds'], cwd=d, env=env, stdin=subprocess.DEVNULL, stdout=open(d + '/run.txt', 'w'),
                         stderr=subprocess.STDOUT, start_new_session=True)
    os.kill(p.pid, signal.SIGSTOP)
    open(d + '/pid', 'w').write('%d %d' % (p.pid, EVERY))
    sys.exit()

pid, EVERY = map(int, open(d + '/pid').read().split())
if cmd == 'end':
    if alive(pid):
        os.kill(pid, signal.SIGKILL)
    sys.exit()

marks = []
logged = os.path.getsize(d + '/run.txt')
t0 = time.time()


def wait(frames):
    """Until so many frames have passed; ends the step if the game stands still for 60 s."""
    goal = max(last(d)[0], 0) + frames
    seen, since = -1, time.time()
    while last(d)[0] < goal:
        if not alive(pid):
            print('THE GAME ENDED')
            return False
        if last(d)[0] != seen:
            seen, since = last(d)[0], time.time()
        elif time.time() - since > 60:
            print('NO FRAME for 60 s after', seen)
            return False
        time.sleep(0.02)
    return True


if alive(pid):
    os.kill(pid, signal.SIGCONT)
ok = alive(pid)
for t in sys.argv[3:]:
    if not ok:
        break
    m = re.fullmatch(r'w(\d+)', t)
    n = re.fullmatch(r'S(\d+)x(\d+)', t)
    b = re.fullmatch(r'(?:T(\d+)/(\d+)|([A-Z]+))(?:\*(\d+))?', t)
    if m:
        ok = wait(int(m[1]))
    elif t == 's':
        marks.append(last(d))
    elif n:
        for _ in range(int(n[1])):
            ok = ok and wait(int(n[2]))
            marks.append(last(d))
    elif b:
        held = int(b[4] or 6)
        line = 'TOUCH %s %s %d' % (b[1], b[2], held) if b[1] else '%s %d' % (b[3], held)
        with open(d + '/ctl', 'a') as f:
            f.write(line + '\n')
        ok = wait(held + 20)
    else:
        print('unknown token', t)
if alive(pid):
    os.kill(pid, signal.SIGSTOP)
marks.append(last(d))
marks = [m for i, m in enumerate(marks) if m[1] and m not in marks[:i]]
new = open(d + '/run.txt', 'rb').read()[logged:].decode('latin1').splitlines()
new = [x[:200] for x in new if not x.startswith('ALSA') and 'CONTROL frame' not in x]
print('\n'.join(new if len(new) < 25 else new[:8] + ['...'] + new[-16:]))
print('frames', [m[0] for m in marks], '%.0f s' % (time.time() - t0))
if marks:
    cols = min(len(marks), 5)
    subprocess.run([sys.executable, HERE + '/../wsl/shots.py', d + '/sheet.png', str(cols), '1'] + [m[1] for m in marks],
                   check=True)
