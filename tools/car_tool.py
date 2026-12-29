#!/usr/bin/env python3
"""The car tool: make the cars' shapes and pictures from photos. Double-click car-tool.bat, or
  python tools/car_tool.py [--no-browser] [--port 8377] [--art FOLDER]
Windows Python, standard library only. It serves tools/car_tool/index.html to this computer only, and reads and
writes art/cars/ and art/car-colours.png. What it overwrites is copied to private/car-tool-backups/ first.
"""
import argparse, http.server, json, os, re, shutil, subprocess, sys, tempfile, threading, time, webbrowser

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
ap = argparse.ArgumentParser()
ap.add_argument('--no-browser', action='store_true')
ap.add_argument('--port', type=int, default=8377)
ap.add_argument('--art', default=os.path.join(ROOT, 'art'))
args = ap.parse_args()
ART = os.environ['ART'] = os.path.abspath(args.art)
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import art

PANELS = ['left', 'right', 'bonnet', 'boot', 'screen', 'rearwin', 'roof', 'nose', 'tail', 'under']
CAR_DIR = os.path.join(ART, 'cars')
COLOURS = os.path.join(ART, 'car-colours.png')
WHEEL = os.path.join(ART, 'car-wheel.png')     # every car's, kept in the first car's colours
lock = threading.Lock()


def folders():
    return json.load(open(os.path.join(CAR_DIR, 'cars.json')))


def indexes(path, pal):            # a picture as rows of colour numbers
    rows, own = art.read_png(path)
    return art.swap(os.path.relpath(path, ART)[:-4].replace('\\', '/'), rows if own else [[0] * len(rows[0]) for _ in rows], pal,
                    new_colours=False, slots=range(2, 14))[0]


def load(folder):
    pals = art.car_palettes()
    pal = pals[folders().index(folder)]
    car = json.load(open(os.path.join(CAR_DIR, folder, 'car.json')))
    pics = {p: indexes(os.path.join(CAR_DIR, folder, p + '.png'), pal) for p in PANELS}
    return dict(folder=folder, car=car, palette=pal[2:14], pics=pics, wheel=indexes(WHEEL, pals[0]))


def text(car):
    num = lambda v: round(float(v), 4)
    return '{\n  "name": %s,\n  "code": %s,\n  "width": %s,\n  "wheels": %s,\n  "points": [\n    %s\n  ]\n}\n' % (
        json.dumps(car['name']), json.dumps(car['code']), num(car['width']), json.dumps([num(v) for v in car['wheels']]),
        ',\n    '.join(json.dumps([num(v) for v in p]) for p in car['points']))


def check(d):
    c = d['car']
    if not re.fullmatch(r'[A-Z0-9 .\-/]{1,8}', c['name']) or not re.fullmatch(r'[A-Z0-9 .\-/]{1,2}', c['code']):
        raise ValueError('The name can have 8 letters and the short name 2: A-Z, 0-9, space, dot, dash or slash.')
    if len(c['points']) != 8 or len(c['wheels']) != 2 or len(d['palette']) != 12:
        raise ValueError('The shape or palette is incomplete.')
    if not all(isinstance(v, int) and 0 <= v <= 0xEEE and not v & 0x111 for v in d['palette']):
        raise ValueError('A colour is out of range.')
    for p in PANELS:
        r = d['pics'][p]
        if not r or len(r) > 200 or len(r[0]) > 200 or any(len(x) != len(r[0]) for x in r) or any(v != 0 and not 2 <= v <= 13 for x in r for v in x):
            raise ValueError('The %s picture is damaged.' % p)


def save(folder, d):
    check(d)
    home = os.path.join(CAR_DIR, folder)
    keep = os.path.join(ROOT, 'private', 'car-tool-backups', '%s %s' % (time.strftime('%Y-%m-%d %H%M%S'), folder))
    while os.path.exists(keep):
        keep += '+'
    shutil.copytree(home, keep)
    shutil.copy(COLOURS, keep)
    shutil.copy(WHEEL, keep)
    try:
        pals = art.car_palettes()
        wheel = indexes(WHEEL, pals[0])
        pal = [0, 0] + d['palette'] + [0, 0]
        pals[folders().index(folder)] = pal
        art.write_colours(COLOURS, pals)
        if folders()[0] == folder:
            art.write_png(WHEEL, wheel, pal)
        for p in PANELS:
            art.write_png(os.path.join(home, p + '.png'), d['pics'][p], pal)
        open(os.path.join(home, 'car.json'), 'w', newline='\n').write(text(d['car']))
        with tempfile.TemporaryDirectory() as t:             # would it build?
            r = subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'gen_car.py'), t], capture_output=True, text=True, env=dict(os.environ, ART=ART))
        if r.returncode:
            raise ValueError((r.stderr.strip().split('\n') or ['The build failed.'])[-1])
        return r.stdout.strip().split('\n')[-1]
    except BaseException:
        for p in os.listdir(keep):
            shutil.copy(os.path.join(keep, p), ART if p in ('car-colours.png', 'car-wheel.png') else home)
        raise


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def reply(self, body, kind='application/json', code=200):
        if not isinstance(body, bytes):
            body = json.dumps(body).encode()
        self.send_response(code)
        self.send_header('Content-Type', kind)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        self.wfile.write(body)

    def ours(self):                # other web pages mustn't be able to use this
        host = 'localhost:%d' % args.port, '127.0.0.1:%d' % args.port
        origin = self.headers.get('Origin')
        return self.headers.get('Host') in host and (origin is None or origin in ['http://' + h for h in host])

    def do_GET(self):
        self.answer(None)

    def do_POST(self):
        if self.headers.get('Content-Type') != 'application/json':
            return self.reply({'error': 'JSON only'}, code=400)
        n = int(self.headers.get('Content-Length', 0))
        self.answer(self.rfile.read(n) if n < 4000000 else b'')

    def answer(self, body):
        if not self.ours():
            return self.reply({'error': 'not from here'}, code=403)
        try:
            with lock:
                m = re.fullmatch(r'/api/car/([a-z0-9_-]+)', self.path)
                if m and m[1] not in folders():
                    return self.reply({'error': 'no such car'}, code=404)
                if body is None and self.path == '/':
                    return self.reply(open(os.path.join(ROOT, 'tools', 'car_tool', 'index.html'), 'rb').read(), 'text/html; charset=utf-8')
                if body is None and self.path == '/api/cars':
                    return self.reply([dict(folder=f, name=json.load(open(os.path.join(CAR_DIR, f, 'car.json')))['name']) for f in folders()])
                if body is None and m:
                    return self.reply(load(m[1]))
                if body is not None and m:
                    return self.reply({'ok': save(m[1], json.loads(body))})
                if body is not None and self.path == '/api/play':
                    subprocess.Popen(['cmd', '/c', 'start', 'Mega rally', 'cmd', '/c', os.path.join(ROOT, 'run.bat')], cwd=ROOT)
                    return self.reply({'ok': 'Building. The game will open in a moment.'})
            self.reply({'error': 'not found'}, code=404)
        except (Exception, SystemExit) as e:
            self.reply({'error': str(e) or type(e).__name__}, code=400)


class Server(http.server.ThreadingHTTPServer):
    allow_reuse_address = False    # or Windows lets a second copy share the port


url = 'http://localhost:%d/' % args.port
try:
    server = Server(('127.0.0.1', args.port), Handler)
except OSError:
    print('The car tool looks to be open already: ' + url)
    if not args.no_browser:
        webbrowser.open(url)
    sys.exit(0)
print('The car tool is at %s\nClose this window when you have finished.' % url, flush=True)
if not args.no_browser:
    webbrowser.open(url)
try:
    server.serve_forever()
except KeyboardInterrupt:
    pass
