#!/usr/bin/env python3
"""
Desk bridge: a tiny server on your Mac that feeds the CYD display.

  /api/mac     CPU, RAM, disk, network, top apps of this Mac
  /api/health  Glucose (FreeStyle Libre via LibreLinkUp or the Ma Sugar CSV) + Whoop
  /            Status page, Whoop sign-in link

Only the Python standard library is used. Config: ~/.desk-bridge/config.json
Run:  python3 desk_bridge.py      (or ./install.sh to start it automatically at login)
"""
import csv, hashlib, json, os, re, secrets, socket, subprocess, threading, time, urllib.parse, urllib.request
from datetime import datetime, timezone, timedelta
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HOME = os.path.expanduser("~/.desk-bridge")
CONFIG_PATH = os.path.join(HOME, "config.json")
WHOOP_TOKENS = os.path.join(HOME, "whoop_tokens.json")
MA_SUGAR_CSV = os.path.expanduser("~/Documents/Ma Sugar/readings.csv")

DEFAULT_CONFIG = {
    "port": 8765,
    "libre_email": "",          # LibreLinkUp *follower* login (same one Ma Sugar uses)
    "libre_password": "",
    "whoop_client_id": "",      # from https://developer.whoop.com (create an app)
    "whoop_client_secret": "",
    "glucose_low": 70,
    "glucose_high": 180,
}


def load_config():
    os.makedirs(HOME, exist_ok=True)
    if not os.path.exists(CONFIG_PATH):
        with open(CONFIG_PATH, "w") as f:
            json.dump(DEFAULT_CONFIG, f, indent=2)
        os.chmod(CONFIG_PATH, 0o600)
    with open(CONFIG_PATH) as f:
        cfg = {**DEFAULT_CONFIG, **json.load(f)}
    return cfg


CFG = load_config()


def http_json(url, data=None, headers=None, method=None, form=False, timeout=20):
    body = None
    headers = dict(headers or {})
    if data is not None:
        if form:
            body = urllib.parse.urlencode(data).encode()
            headers.setdefault("Content-Type", "application/x-www-form-urlencoded")
        else:
            body = json.dumps(data).encode()
            headers.setdefault("Content-Type", "application/json")
    req = urllib.request.Request(url, data=body, headers=headers, method=method)
    try:
        with urllib.request.urlopen(req, timeout=timeout) as r:
            return r.status, json.loads(r.read() or b"null")
    except urllib.error.HTTPError as e:
        try:
            return e.code, json.loads(e.read() or b"null")
        except Exception:
            return e.code, None


# --------------------------------------------------------------------------- Mac stats
def sh(cmd):
    return subprocess.run(cmd, capture_output=True, text=True, timeout=15).stdout


class MacStats:
    def __init__(self):
        self.data = {}
        self.prev_net = None
        threading.Thread(target=self.loop, daemon=True).start()

    def loop(self):
        while True:
            try:
                self.sample()
            except Exception as e:
                print("mac stats error:", e)
            time.sleep(2)

    def sample(self):
        d = {"host": socket.gethostname().split(".")[0]}
        # CPU + top processes (second sample of `top` is the accurate one)
        out = sh(["top", "-l", "2", "-s", "1", "-n", "6", "-o", "cpu", "-stats", "command,cpu"])
        part = out.split("Processes:")[-1]
        m = re.search(r"CPU usage:\s*([\d.]+)% user,\s*([\d.]+)% sys", part)
        d["cpu"] = round(float(m.group(1)) + float(m.group(2)), 1) if m else 0
        top, seen_header = [], False
        for line in part.splitlines():
            if line.startswith("COMMAND"):
                seen_header = True
                continue
            if seen_header and line.strip():
                name, _, cpu = line.rstrip().rpartition(" ")
                try:
                    if name.strip() not in ("top", "kernel_task"):
                        top.append({"name": name.strip(), "cpu": float(cpu)})
                except ValueError:
                    pass
        d["top"] = top[:3]
        # RAM
        vm = sh(["vm_stat"])
        page = int(re.search(r"page size of (\d+)", vm).group(1))
        def pages(label):
            m = re.search(label + r":\s+(\d+)", vm)
            return int(m.group(1)) if m else 0
        used = (pages("Pages active") + pages("Pages wired down") + pages("Pages occupied by compressor")) * page
        total = int(sh(["sysctl", "-n", "hw.memsize"]).strip())
        d["ram_used_gb"] = round(used / 2**30, 1)
        d["ram_total_gb"] = round(total / 2**30)
        d["ram_pct"] = round(used * 100 / total, 1)
        # Disk
        st = os.statvfs("/System/Volumes/Data" if os.path.exists("/System/Volumes/Data") else "/")
        tot, free = st.f_blocks * st.f_frsize, st.f_bavail * st.f_frsize
        d["disk_pct"] = round((tot - free) * 100 / tot, 1)
        d["disk_free_gb"] = round(free / 1e9)
        # Network (sum of en* interfaces)
        rx = tx = 0
        for line in sh(["netstat", "-ib", "-n"]).splitlines()[1:]:
            f = line.split()
            if len(f) >= 10 and f[0].startswith("en") and f[2].startswith("<Link"):
                rx += int(f[-5]); tx += int(f[-2])
        now = time.time()
        if self.prev_net:
            dt = now - self.prev_net[0]
            d["net_down_kbps"] = round(max(0, rx - self.prev_net[1]) / dt / 1024, 1)
            d["net_up_kbps"] = round(max(0, tx - self.prev_net[2]) / dt / 1024, 1)
        else:
            d["net_down_kbps"] = d["net_up_kbps"] = 0
        self.prev_net = (now, rx, tx)
        # Load + uptime
        d["load"] = [round(x, 2) for x in os.getloadavg()]
        m = re.search(r"sec = (\d+)", sh(["sysctl", "-n", "kern.boottime"]))
        d["uptime_h"] = int((now - int(m.group(1))) / 3600) if m else 0
        self.data = d


# --------------------------------------------------------------------------- Glucose
class Libre:
    """Read-only LibreLinkUp follower client (same API the Ma Sugar app uses)."""
    BASE = "https://api.libreview.io"

    def __init__(self):
        self.version = "4.16.0"
        self.base = self.BASE
        self.token = None
        self.expiry = 0
        self.account_id = None
        self.patient_id = None
        self.cache = None
        self.cache_at = 0
        self.lock = threading.Lock()

    def headers(self):
        h = {"product": "llu.ios", "version": self.version, "Accept": "application/json",
             "Cache-Control": "no-cache",
             "User-Agent": "Mozilla/5.0 (iPhone; CPU OS 17_4 like Mac OS X) AppleWebKit/536.26 (KHTML, like Gecko) Version/17.4 Mobile/10A5355d Safari/8536.25"}
        if self.token:
            h["Authorization"] = "Bearer " + self.token
        if self.account_id:
            h["Account-Id"] = self.account_id
        return h

    def login(self):
        self.token = self.account_id = None
        for _ in range(4):
            code, j = http_json(self.base + "/llu/auth/login",
                                {"email": CFG["libre_email"], "password": CFG["libre_password"]}, self.headers())
            data = (j or {}).get("data") or {}
            if data.get("minimumVersion"):
                self.version = data["minimumVersion"]; continue
            if data.get("redirect") and data.get("region"):
                self.base = f"https://api-{data['region']}.libreview.io"; continue
            status = (j or {}).get("status")
            if status == 2: raise RuntimeError("LibreLinkUp rejected the email or password")
            if status == 4: raise RuntimeError("Open LibreLinkUp once and accept the terms")
            if status != 0 or "authTicket" not in data: raise RuntimeError(f"LibreLinkUp login failed (HTTP {code})")
            self.token = data["authTicket"]["token"]
            self.expiry = data["authTicket"].get("expires", time.time() + 3600)
            self.account_id = hashlib.sha256(data["user"]["id"].encode()).hexdigest()
            return
        raise RuntimeError("LibreLinkUp kept redirecting the login")

    @staticmethod
    def parse(m):
        try:
            t = datetime.strptime(m["FactoryTimestamp"], "%m/%d/%Y %I:%M:%S %p").replace(tzinfo=timezone.utc)
            return t, int(round(m["ValueInMgPerDl"])), int(m.get("TrendArrow") or 0)
        except Exception:
            return None

    def fetch(self):
        with self.lock:
            if self.cache and time.time() - self.cache_at < 55:
                return self.cache
            if not self.token or self.expiry < time.time() + 120:
                self.login()
            if not self.patient_id:
                _, j = http_json(self.base + "/llu/connections", headers=self.headers())
                lst = (j or {}).get("data") or []
                if not lst: raise RuntimeError("This LibreLinkUp account isn't following anyone yet")
                self.patient_id = lst[0]["patientId"]
            code, j = http_json(f"{self.base}/llu/connections/{self.patient_id}/graph", headers=self.headers())
            if code == 401:
                self.token = None
                raise RuntimeError("LibreLinkUp session expired, retrying")
            data = (j or {}).get("data") or {}
            conn = data.get("connection") or {}
            latest = self.parse(conn.get("glucoseMeasurement") or {})
            hist = [r for r in (self.parse(m) for m in data.get("graphData") or []) if r]
            if latest: hist.append(latest)
            self.cache = (latest, hist)
            self.cache_at = time.time()
            return self.cache


LIBRE = Libre()


def read_ma_sugar_csv():
    """Readings Ma Sugar already logged: [(datetime_utc, mgdl, trend)] for the last 3 h."""
    rows = []
    cutoff = datetime.now(timezone.utc) - timedelta(hours=3)
    with open(MA_SUGAR_CSV) as f:
        f.seek(0, 2); size = f.tell(); f.seek(max(0, size - 20000))
        for r in csv.reader(f.read().splitlines()):
            try:
                t = datetime.fromisoformat(r[0].replace("Z", "+00:00"))
                if t >= cutoff:
                    rows.append((t, int(r[2]), int(r[3]) if len(r) > 3 and r[3] else 0))
            except Exception:
                continue
    return rows


def glucose():
    rows, err = [], None
    # 1) Ma Sugar's CSV if it's fresh (no extra login needed)
    try:
        rows = read_ma_sugar_csv()
        if rows and (datetime.now(timezone.utc) - rows[-1][0]).total_seconds() > 900:
            rows = []
    except FileNotFoundError:
        pass
    except PermissionError:
        err = "Allow Python to read ~/Documents (System Settings > Privacy > Files and Folders)"
    # 2) LibreLinkUp directly
    if not rows and CFG["libre_email"]:
        try:
            latest, hist = LIBRE.fetch()
            cutoff = datetime.now(timezone.utc) - timedelta(hours=3)
            rows = [r for r in hist if r[0] >= cutoff]
            if latest and (not rows or rows[-1][0] != latest[0]): rows.append(latest)
        except Exception as e:
            err = str(e)
    if not rows:
        return None, err or "No glucose yet: run Ma Sugar, or add libre_email/libre_password in ~/.desk-bridge/config.json"
    rows.sort(key=lambda r: r[0])
    t, v, trend = rows[-1]
    values = [r[1] for r in rows]
    step = max(1, len(values) // 36)
    hist = values[::step][-36:]
    if hist[-1] != v: hist.append(v)
    return {"mgdl": v, "trend": trend or 3, "age_min": int((datetime.now(timezone.utc) - t).total_seconds() // 60),
            "low": CFG["glucose_low"], "high": CFG["glucose_high"], "history": hist}, None


# --------------------------------------------------------------------------- Whoop
class Whoop:
    API = "https://api.prod.whoop.com/developer"
    AUTH = "https://api.prod.whoop.com/oauth/oauth2/auth"
    TOKEN = "https://api.prod.whoop.com/oauth/oauth2/token"
    SCOPES = "offline read:recovery read:cycles read:sleep read:profile read:body_measurement"

    def __init__(self):
        self.lock = threading.Lock()
        self.cache, self.cache_at = None, 0
        self.state = None
        self.tokens = None
        if os.path.exists(WHOOP_TOKENS):
            with open(WHOOP_TOKENS) as f:
                self.tokens = json.load(f)

    def redirect_uri(self):
        return f"http://localhost:{CFG['port']}/whoop/callback"

    def login_url(self):
        self.state = secrets.token_hex(4)  # 8 characters, as WHOOP asks
        q = {"response_type": "code", "client_id": CFG["whoop_client_id"], "redirect_uri": self.redirect_uri(),
             "scope": self.SCOPES, "state": self.state}
        return self.AUTH + "?" + urllib.parse.urlencode(q)

    def save(self, j):
        j["expires_at"] = time.time() + int(j.get("expires_in", 3600))
        self.tokens = j
        with open(WHOOP_TOKENS, "w") as f:
            json.dump(j, f)
        os.chmod(WHOOP_TOKENS, 0o600)

    def exchange(self, code, state):
        if state != self.state:
            raise RuntimeError("State mismatch, start the sign-in again")
        c, j = http_json(self.TOKEN, {"grant_type": "authorization_code", "code": code,
                                      "client_id": CFG["whoop_client_id"], "client_secret": CFG["whoop_client_secret"],
                                      "redirect_uri": self.redirect_uri()}, form=True)
        if c != 200: raise RuntimeError(f"Token exchange failed: HTTP {c} {j}")
        self.save(j)

    def access_token(self):
        if self.tokens["expires_at"] < time.time() + 120:
            c, j = http_json(self.TOKEN, {"grant_type": "refresh_token", "refresh_token": self.tokens["refresh_token"],
                                          "client_id": CFG["whoop_client_id"], "client_secret": CFG["whoop_client_secret"],
                                          "scope": "offline"}, form=True)
            if c != 200: raise RuntimeError("Whoop sign-in expired: open the bridge page and sign in again")
            self.save(j)
        return self.tokens["access_token"]

    def get(self, path):
        c, j = http_json(self.API + path, headers={"Authorization": "Bearer " + self.access_token()})
        if c != 200: raise RuntimeError(f"Whoop API {path}: HTTP {c}")
        return j

    def fetch(self):
        if not CFG["whoop_client_id"]:
            return None, "Add your Whoop app keys to ~/.desk-bridge/config.json (see README)"
        if not self.tokens:
            return None, f"Sign in to Whoop: open http://localhost:{CFG['port']} on the Mac"
        with self.lock:
            if self.cache and time.time() - self.cache_at < 600:
                return self.cache, None
            try:
                out = {}
                rec = (self.get("/v2/recovery?limit=1").get("records") or [{}])[0].get("score") or {}
                out["recovery"] = rec.get("recovery_score")
                out["hrv"] = rec.get("hrv_rmssd_milli")
                out["rhr"] = rec.get("resting_heart_rate")
                out["spo2"] = rec.get("spo2_percentage")
                out["skin_temp"] = rec.get("skin_temp_celsius")
                sleeps = self.get("/v2/activity/sleep?limit=5").get("records") or []
                sleep = next((s for s in sleeps if not s.get("nap") and s.get("score")), None)
                if sleep:
                    sc = sleep["score"]; st = sc.get("stage_summary") or {}
                    asleep = sum(st.get(k, 0) for k in ("total_light_sleep_time_milli", "total_slow_wave_sleep_time_milli", "total_rem_sleep_time_milli"))
                    out["sleep_perf"] = sc.get("sleep_performance_percentage")
                    out["sleep_hours"] = round(asleep / 3.6e6, 1)
                cyc = (self.get("/v2/cycle?limit=1").get("records") or [{}])[0].get("score") or {}
                out["strain"] = cyc.get("strain")
                out["kcal"] = round(cyc["kilojoule"] / 4.184) if cyc.get("kilojoule") else None
                out["avg_hr"] = cyc.get("average_heart_rate")
                out = {k: v for k, v in out.items() if v is not None}
                self.cache, self.cache_at = out, time.time()
                return out, None
            except Exception as e:
                if self.cache: return self.cache, None
                return None, str(e)


WHOOP = Whoop()
MAC = MacStats()


# --------------------------------------------------------------------------- HTTP
def lan_ip():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(("10.255.255.255", 1)); return s.getsockname()[0]
    except Exception:
        return "127.0.0.1"
    finally:
        s.close()


def local_hostname():
    try:
        return subprocess.run(["scutil", "--get", "LocalHostName"], capture_output=True, text=True).stdout.strip() + ".local"
    except Exception:
        return socket.gethostname()


class Handler(BaseHTTPRequestHandler):
    def send(self, code, body, ctype="application/json"):
        b = body if isinstance(body, bytes) else body.encode()
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def log_message(self, *a):
        pass

    def do_GET(self):
        u = urllib.parse.urlparse(self.path)
        q = dict(urllib.parse.parse_qsl(u.query))
        if u.path == "/api/ping":
            return self.send(200, json.dumps({"ok": True}))
        if u.path == "/api/mac":
            return self.send(200, json.dumps(MAC.data))
        if u.path == "/api/health":
            g, gerr = glucose()
            w, werr = WHOOP.fetch()
            out = {"glucose": g, "whoop": w}
            if gerr: out["glucose_error"] = gerr
            if werr: out["whoop_error"] = werr
            return self.send(200, json.dumps(out))
        local = self.client_address[0] in ("127.0.0.1", "::1")
        if u.path == "/whoop/login" and local:
            self.send_response(302); self.send_header("Location", WHOOP.login_url()); self.end_headers(); return
        if u.path == "/whoop/callback" and local:
            try:
                WHOOP.exchange(q.get("code", ""), q.get("state", ""))
                msg = "Whoop connected. You can close this tab."
            except Exception as e:
                msg = f"Whoop sign-in failed: {e}"
            return self.send(200, f"<meta name=viewport content='width=device-width'><h2>{msg}</h2><a href=/>Back</a>", "text/html")
        if u.path == "/":
            g, gerr = glucose()
            w, werr = WHOOP.fetch()
            addr = f"{local_hostname()}:{CFG['port']}"
            html = f"""<meta name=viewport content='width=device-width'><style>body{{font-family:system-ui;max-width:640px;margin:30px auto;padding:0 14px}}code{{background:#eee;padding:2px 5px}}</style>
<h1>Desk bridge is running</h1>
<p>On the display's settings page (<a href=http://cyd.local>http://cyd.local</a>) set <b>Mac helper</b> to
<code>{addr}</code> or <code>{lan_ip()}:{CFG['port']}</code></p>
<h2>Glucose</h2><p>{'OK: ' + str(g['mgdl']) + ' mg/dL, ' + str(g['age_min']) + ' min ago' if g else gerr}</p>
<h2>Whoop</h2><p>{'OK: recovery ' + str(w.get('recovery')) + '%' if w else werr}</p>
<p>{'<a href=/whoop/login>Sign in to Whoop</a>' if CFG['whoop_client_id'] and local else ''}</p>
<h2>Mac</h2><pre>{json.dumps(MAC.data, indent=1)}</pre>
<p>Config: <code>{CONFIG_PATH}</code> (restart the bridge after editing)</p>"""
            return self.send(200, html, "text/html")
        self.send(404, json.dumps({"error": "not found"}))


if __name__ == "__main__":
    port = int(CFG["port"])
    print(f"Desk bridge on http://{local_hostname()}:{port}  (http://{lan_ip()}:{port})")
    print(f"Open http://localhost:{port} for status and Whoop sign-in")
    ThreadingHTTPServer(("0.0.0.0", port), Handler).serve_forever()
