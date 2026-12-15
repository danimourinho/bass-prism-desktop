#!/usr/bin/env python3
# A pretend TONE3000 for testing the pedal without the internet:  python3 fake-tone3000.py <port>
# It checks the sign-in like the real one (PKCE, one-time codes, tokens). GET /ctl?name=value changes how it behaves:
#   pick=cancel   the player closes the Select page      expire=1   all access tokens stop working
#   revoke=1      the saved sign-in stops working        slow=SEC   IR downloads and token refreshes take SEC seconds
import base64, hashlib, io, json, math, struct, sys, time, urllib.parse as up
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
PORT = int(sys.argv[1]); SITE = 'http://127.0.0.1:%d' % PORT
KEY, BACK = 't3k_pub_', 'bassprismfree://callback'
ctl = {'pick': '', 'slow': '0'}; codes = {}; access = set(); refresh = set(); count = [0]

def wav(n):
    rate, s = 48000, b''
    for i in range(4000):
        t = i / rate
        s += struct.pack('<h', int(20000 * math.exp(-t * 400) * math.cos(6.283 * (900 + 250 * n) * t)))
    return b'RIFF' + struct.pack('<I', 36 + len(s)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, 1, rate, rate * 2, 2, 16) + b'data' + struct.pack('<I', len(s)) + s

def picture():
    from PIL import Image, ImageDraw
    im = Image.new('RGB', (400, 400), (74, 48, 34)); d = ImageDraw.Draw(im)
    for r in range(4):
        for c in range(2): d.ellipse((45 + c * 165, 18 + r * 94, 190 + c * 165, 100 + r * 94), fill=(22, 22, 24), outline=(150, 120, 90), width=5)
    b = io.BytesIO(); im.save(b, 'PNG'); return b.getvalue()

NAMES = ['57 edge of cone', '57 centre', '421 edge', 'Ribbon close', 'Ribbon far', 'D112 low', 'Mix dark', 'Mix bright', 'Room', 'Café blend']
TONE = {'id': 4242, 'title': 'Vintage 8x10 Fridge', 'gear': 'cab', 'format': 'ir', 'license': 'cc-by', 'url': 'https://www.tone3000.com/tones/4242',
        'description': 'Example tone: an old eight by ten bass cabinet, with ten microphone positions from dark to bright.',
        'images': [SITE + '/pic.png'], 'user': {'username': 'lowend_lab', 'display_name': 'lowend_lab'}}

class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def out(self, code, body=b'', kind='application/json', extra={}):
        if not isinstance(body, bytes): body = json.dumps(body).encode()
        self.send_response(code); self.send_header('Content-Type', kind); self.send_header('Content-Length', str(len(body)))
        for k, v in extra.items(): self.send_header(k, v)
        self.end_headers()
        try: self.wfile.write(body)
        except OSError: pass   # the pedal hung up (Cancel)
    def tokens(self):
        count[0] += 1; a, r = 'acc%d' % count[0], 'ref%d' % count[0]; access.add(a); refresh.add(r)
        self.out(200, {'access_token': a, 'refresh_token': r, 'expires_in': 3600, 'token_type': 'bearer'})
    def do_POST(self):
        f = dict(up.parse_qsl(self.rfile.read(int(self.headers['Content-Length'])).decode()))
        if self.path != '/api/v1/oauth/token' or not f.get('client_id', '').startswith(KEY): return self.out(400, {'error': 'invalid_client'})
        if f['grant_type'] == 'authorization_code':
            ch = codes.pop(f['code'], None)
            got = base64.urlsafe_b64encode(hashlib.sha256(f['code_verifier'].encode()).digest()).rstrip(b'=').decode()
            if ch is None or ch != got or f['redirect_uri'] != BACK: return self.out(400, {'error': 'invalid_grant'})
            return self.tokens()
        time.sleep(float(ctl['slow']))
        if f['refresh_token'] not in refresh: return self.out(400, {'error': 'invalid_grant'})
        refresh.discard(f['refresh_token']); self.tokens()
    def do_GET(self):
        u = up.urlparse(self.path); q = dict(up.parse_qsl(u.query))
        if u.path == '/ctl':
            if 'expire' in q or 'revoke' in q: access.clear()
            if 'revoke' in q: refresh.clear()
            ctl.update(q); return self.out(200, {})
        if u.path == '/api/v1/oauth/authorize':
            ok = (q.get('client_id', '').startswith(KEY) and q.get('redirect_uri') == BACK and q.get('response_type') == 'code'
                  and q.get('code_challenge_method') == 'S256' and len(q.get('state', '')) > 15 and
                  ((q.get('prompt') == 'select_tone' and q.get('gears') == 'cab' and q.get('format') == 'ir') or (q.get('prompt') == 'load_tone' and q.get('tone_id'))))
            if not ok: return self.out(400, {'error': 'bad authorize request'})
            if ctl['pick'] == 'cancel': a = {'canceled': 'true', 'state': q['state']}
            else:
                code = 'code%d' % time.time_ns(); codes[code] = q['code_challenge']
                a = {'code': code, 'state': q['state'], 'tone_id': q.get('tone_id', '4242')}
            return self.out(302, extra={'Location': BACK + '?' + up.urlencode(a)})
        if u.path == '/pic.png':
            return self.out(400 if self.headers.get('Authorization') else 200, picture(), 'image/png')   # must come without the token
        if self.headers.get('Authorization', '').replace('Bearer ', '') not in access: return self.out(401, {'error': 'unauthorized'})
        if u.path == '/api/v1/tones/4242': return self.out(200, TONE)
        if u.path == '/api/v1/models':
            return self.out(200, {'data': [{'id': 900 + i, 'name': n, 'model_url': SITE + '/dl/%d' % i} for i, n in enumerate(NAMES)]})
        if u.path.startswith('/dl/'): return self.out(302, extra={'Location': u.path.replace('/dl/', '/file/')})   # the real one may redirect
        if u.path.startswith('/file/'):
            time.sleep(float(ctl['slow'])); return self.out(200, wav(int(u.path[6:])), 'audio/wav')
        self.out(404, {})
ThreadingHTTPServer(('127.0.0.1', PORT), H).serve_forever()
