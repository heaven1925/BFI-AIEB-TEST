#!/usr/bin/env python3
"""
VS Code'daki F5 akisini VS Code arayuzu olmadan dener.

VS Code'un F5'te calistirdigi debug adaptorunu (cppdbg = OpenDebugAD7.exe) dogrudan baslatir
ve .vscode/launch.json icindeki ayari ona aynen gonderir (DAP protokolu). Boylece launch.json'da
yapilan bir degisiklik, kart takiliyken su sirayla sinanir:
  1) OpenOCD'nin baslamasi, GDB'nin baglanmasi, programin eSRAM'e yuklenmesi
  2) main() basinda durma
  3) kaynak satirina breakpoint, breakpoint'te durma, degisken okuma
  4) devam edip ayni breakpoint'e ikinci kez gelme (program gercekten kosuyor mu)
  5) tek adim (F10) ve calisirken duraklatma (F6)
  6) oturumu kapatma (OpenOCD kapanmali)

Kullanim (once derleyin: scripts\\build.ps1):
  python scripts\\dev\\f5-check.py                 -> proje klasorundeki .vscode
  python scripts\\dev\\f5-check.py --workspace ..  -> ust klasordeki .vscode (uretilmis kopya)

Python 3 gerekir; ek paket gerekmez. Cikis kodu 0 = hepsi gecti.
"""
import argparse
import glob
import json
import os
import queue
import re
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))


def load_jsonc(path):
    """Yorum satirlari (// ...) ve sondaki virgulleri olan JSON'u okur."""
    with open(path, encoding="utf-8-sig") as f:
        text = f.read()
    text = re.sub(r"^\s*//.*$", "", text, flags=re.M)
    text = re.sub(r",(\s*[}\]])", r"\1", text)
    return json.loads(text)


def resolve(value, workspace, settings):
    """${workspaceFolder} ve ${config:...} degiskenlerini VS Code gibi acar."""
    if isinstance(value, str):
        value = value.replace("${workspaceFolder}", workspace.replace("\\", "/"))
        return re.sub(r"\$\{config:([^}]+)\}", lambda m: str(settings[m.group(1)]), value)
    if isinstance(value, list):
        return [resolve(v, workspace, settings) for v in value]
    if isinstance(value, dict):
        return {k: resolve(v, workspace, settings) for k, v in value.items()}
    return value


class Dap:
    def __init__(self, adapter, log):
        self.p = subprocess.Popen([adapter], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  stderr=subprocess.DEVNULL)
        self.seq = 0
        self.q = queue.Queue()
        self.responses = {}
        self.events = []
        self.log = log
        threading.Thread(target=self._reader, daemon=True).start()

    def _reader(self):
        out = self.p.stdout
        while True:
            length = None
            while True:
                line = out.readline()
                if not line:
                    self.q.put(None)
                    return
                line = line.strip()
                if not line:
                    break
                if line.lower().startswith(b"content-length:"):
                    length = int(line.split(b":")[1])
            if length is None:
                continue
            body = out.read(length)
            msg = json.loads(body.decode("utf-8"))
            self.log.write("<- " + json.dumps(msg, ensure_ascii=False) + "\n")
            self.log.flush()
            self.q.put(msg)

    def send(self, command, arguments=None):
        self.seq += 1
        msg = {"seq": self.seq, "type": "request", "command": command}
        if arguments is not None:
            msg["arguments"] = arguments
        data = json.dumps(msg).encode("utf-8")
        self.log.write("-> " + json.dumps(msg, ensure_ascii=False) + "\n")
        self.p.stdin.write(b"Content-Length: %d\r\n\r\n" % len(data) + data)
        self.p.stdin.flush()
        return self.seq

    def _pump(self, deadline, what):
        """Adaptorden bir mesaj okur; yanitlari ve olaylari ayri ayri saklar."""
        left = deadline - time.time()
        if left <= 0:
            raise TimeoutError("zaman asimi: " + what)
        try:
            msg = self.q.get(timeout=left)
        except queue.Empty:
            raise TimeoutError("zaman asimi: " + what)
        if msg is None:
            raise RuntimeError("debug adaptoru kapandi: " + what)
        if msg.get("type") == "response":
            self.responses[msg["request_seq"]] = msg
        elif msg.get("type") == "event":
            if msg["event"] == "output":
                text = msg["body"].get("output", "").rstrip()
                if text and msg["body"].get("category") in ("stderr", "important"):
                    print("     | " + text)
            else:
                self.events.append(msg)

    def wait_response(self, seq, timeout, what):
        deadline = time.time() + timeout
        while seq not in self.responses:
            self._pump(deadline, what)
        msg = self.responses.pop(seq)
        if not msg.get("success", True):
            raise RuntimeError("%s basarisiz: %s" % (msg.get("command"), msg.get("message")))
        return msg

    def request(self, command, arguments=None, timeout=30):
        return self.wait_response(self.send(command, arguments), timeout, command)

    def wait_event(self, name, timeout):
        """Adi verilen ilk olayi dondurur (daha once gelmis ve beklememis olsa da)."""
        deadline = time.time() + timeout
        while True:
            for i, msg in enumerate(self.events):
                if msg["event"] == name:
                    return self.events.pop(i)
            self._pump(deadline, "'%s' olayi" % name)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    ap.add_argument("--workspace", default=PROJECT, help="VS Code'da acilan klasor (.vscode'un bulundugu yer)")
    ap.add_argument("--bp-file", default="firmware/apps/blink/main.c", help="breakpoint dosyasi (projeye gore)")
    ap.add_argument("--bp-text", default="g_blink_count++", help="breakpoint konacak satirdaki metin")
    ap.add_argument("--watch", default="g_blink_count", help="breakpoint'te okunacak degisken")
    ap.add_argument("--adapter", default=None, help="OpenDebugAD7.exe yolu (varsayilan: kurulu cpptools)")
    args = ap.parse_args()

    workspace = os.path.abspath(args.workspace)
    adapter = args.adapter
    if not adapter:
        found = sorted(glob.glob(os.path.expanduser(
            "~/.vscode/extensions/ms-vscode.cpptools-*/debugAdapters/bin/OpenDebugAD7.exe")))
        if not found:
            sys.exit("OpenDebugAD7.exe bulunamadi: VS Code'da C/C++ (ms-vscode.cpptools) eklentisi kurulu mu?")
        adapter = found[-1]

    settings = load_jsonc(os.path.join(workspace, ".vscode", "settings.json"))
    launch = load_jsonc(os.path.join(workspace, ".vscode", "launch.json"))
    config = resolve(launch["configurations"][0], workspace, settings)
    config.pop("preLaunchTask", None)          # derleme ayri yapilir
    print("launch.json : " + os.path.join(workspace, ".vscode", "launch.json"))
    print("ayar        : " + config["name"])
    print("program     : " + config["program"])
    if not os.path.exists(config["program"]):
        sys.exit("ELF yok; once derleyin (scripts\\build.ps1)")

    bp_path = os.path.join(PROJECT, args.bp_file.replace("/", os.sep))
    with open(bp_path, encoding="utf-8") as f:
        bp_line = next(i for i, line in enumerate(f, 1) if args.bp_text in line)

    log_dir = os.path.join(PROJECT, "build", "_log")
    os.makedirs(log_dir, exist_ok=True)
    log = open(os.path.join(log_dir, "f5-check.dap.log"), "w", encoding="utf-8")

    steps = []

    def ok(text):
        steps.append(text)
        print("  [OK] " + text)

    dap = Dap(adapter, log)
    try:
        dap.request("initialize", {
            "clientID": "vscode", "clientName": "Visual Studio Code", "adapterID": "cppdbg",
            "pathFormat": "path", "linesStartAt1": True, "columnsStartAt1": True,
            "supportsVariableType": True, "supportsRunInTerminalRequest": False, "locale": "en",
        })
        launch_seq = dap.send("launch", config)
        dap.wait_event("initialized", 90)
        ok("OpenOCD basladi, GDB baglandi, program yuklendi")

        resp = dap.request("setBreakpoints", {
            "source": {"path": bp_path},
            "breakpoints": [{"line": bp_line}],
        })
        dap.request("configurationDone")
        dap.wait_response(launch_seq, 60, "launch")

        def where(stopped):
            tid = stopped["body"].get("threadId", 1)
            frames = dap.request("stackTrace", {"threadId": tid, "startFrame": 0, "levels": 1})
            top = frames["body"]["stackFrames"][0]
            return tid, top

        def read_var(frame_id):
            r = dap.request("evaluate", {"expression": args.watch, "frameId": frame_id, "context": "watch"})
            return r["body"]["result"]

        # 1. durus: main() basi
        stopped = dap.wait_event("stopped", 60)
        tid, top = where(stopped)
        if top["name"].split("(")[0].strip() != "main":
            raise RuntimeError("main() yerine '%s' icinde durdu" % top["name"])
        ok("main() basinda durdu: %s:%d" % (os.path.basename(top["source"]["path"]), top["line"]))

        # 2. durus: breakpoint
        values = []
        for n in (1, 2):
            dap.request("continue", {"threadId": tid})
            stopped = dap.wait_event("stopped", 30)
            tid, top = where(stopped)
            if top["line"] != bp_line:
                raise RuntimeError("beklenen satir %d, durulan satir %d (%s)" % (bp_line, top["line"], top["name"]))
            values.append(read_var(top["id"]))
            ok("breakpoint %d. kez: %s:%d  %s = %s" % (n, os.path.basename(top["source"]["path"]),
                                                       top["line"], args.watch, values[-1]))
        if values[0] == values[1]:
            raise RuntimeError("%s degismedi (%s): program ilerlemiyor" % (args.watch, values[0]))

        # yerel degiskenler (Variables paneli)
        scopes = dap.request("scopes", {"frameId": top["id"]})["body"]["scopes"]
        local = dap.request("variables", {"variablesReference": scopes[0]["variablesReference"]})
        names = ", ".join("%s=%s" % (v["name"], v["value"]) for v in local["body"]["variables"])
        ok("yerel degiskenler okundu: " + names)

        # tek adim (Step Over, F10)
        dap.request("next", {"threadId": tid})
        stopped = dap.wait_event("stopped", 30)
        tid, top = where(stopped)
        if top["line"] <= bp_line:
            raise RuntimeError("adimdan sonra satir ilerlemedi (%d)" % top["line"])
        ok("tek adim (F10): %s:%d" % (os.path.basename(top["source"]["path"]), top["line"]))

        # breakpoint'i kaldir, kostur, calisirken duraklat (Pause, F6)
        dap.request("setBreakpoints", {"source": {"path": bp_path}, "breakpoints": []})
        dap.request("continue", {"threadId": tid})
        time.sleep(1.5)
        dap.request("pause", {"threadId": tid})
        stopped = dap.wait_event("stopped", 30)
        tid, top = where(stopped)
        ok("calisirken duraklatildi (F6): %s()  %s = %s" % (top["name"].split("(")[0], args.watch, read_var(top["id"])))

        dap.request("disconnect", {"terminateDebuggee": True}, timeout=30)
        ok("oturum kapatildi")
    except Exception as e:                                   # noqa: BLE001
        print("  [HATA] " + str(e))
        print("  Ayrinti: " + log.name)
        try:
            dap.send("disconnect", {"terminateDebuggee": True})
            time.sleep(2)
        except Exception:                                    # noqa: BLE001
            pass
        dap.p.kill()
        return 1
    finally:
        log.close()

    try:
        dap.p.wait(timeout=10)
    except subprocess.TimeoutExpired:
        dap.p.kill()
    time.sleep(1)
    left = subprocess.run(["tasklist", "/FI", "IMAGENAME eq openocd.exe", "/NH"],
                          capture_output=True, text=True).stdout
    if "openocd.exe" in left:
        print("  [HATA] openocd.exe hala calisiyor")
        return 1
    ok("OpenOCD kapandi")
    print("F5 akisi: %d/%d adim gecti" % (len(steps), len(steps)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
