#!/usr/bin/env python3
"""
Exercises the VS Code F5 flow without the VS Code user interface.

Starts the debug adapter that VS Code runs on F5 (cppdbg = OpenDebugAD7.exe) directly and sends
it the configuration from .vscode/launch.json unchanged (DAP protocol). A change to launch.json
is thus verified with the board connected, in this order:
  1) OpenOCD starts, GDB connects, the program is loaded into eSRAM
  2) stop at the start of main()
  3) breakpoint on a source line, stop at the breakpoint, read a variable
  4) continue and hit the same breakpoint again (is the program really running?)
  5) single step (F10) and pause while running (F6)
  6) close the session (OpenOCD must exit)

Usage (build first: scripts\\build.ps1):
  python scripts\\dev\\f5-check.py                 -> .vscode of the project folder
  python scripts\\dev\\f5-check.py --workspace ..  -> .vscode of the parent folder (generated copy)

Requires Python 3; no extra packages. Exit code 0 = all steps passed.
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
    """Reads JSON with comment lines (// ...) and trailing commas."""
    with open(path, encoding="utf-8-sig") as f:
        text = f.read()
    text = re.sub(r"^\s*//.*$", "", text, flags=re.M)
    text = re.sub(r",(\s*[}\]])", r"\1", text)
    return json.loads(text)


def resolve(value, workspace, settings):
    """Expands ${workspaceFolder} and ${config:...} like VS Code does."""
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
        """Reads one message from the adapter; keeps responses and events separately."""
        left = deadline - time.time()
        if left <= 0:
            raise TimeoutError("timeout: " + what)
        try:
            msg = self.q.get(timeout=left)
        except queue.Empty:
            raise TimeoutError("timeout: " + what)
        if msg is None:
            raise RuntimeError("debug adapter exited: " + what)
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
            raise RuntimeError("%s failed: %s" % (msg.get("command"), msg.get("message")))
        return msg

    def request(self, command, arguments=None, timeout=30):
        return self.wait_response(self.send(command, arguments), timeout, command)

    def wait_event(self, name, timeout):
        """Returns the first event with the given name (even if it arrived earlier)."""
        deadline = time.time() + timeout
        while True:
            for i, msg in enumerate(self.events):
                if msg["event"] == name:
                    return self.events.pop(i)
            self._pump(deadline, "'%s' event" % name)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    ap.add_argument("--workspace", default=PROJECT, help="folder opened in VS Code (location of .vscode)")
    ap.add_argument("--bp-file", default="firmware/apps/blink/main.c", help="breakpoint file (relative to the project)")
    ap.add_argument("--bp-text", default="g_blink_count++", help="text on the line that gets the breakpoint")
    ap.add_argument("--watch", default="g_blink_count", help="variable to read at the breakpoint")
    ap.add_argument("--adapter", default=None, help="path to OpenDebugAD7.exe (default: installed cpptools)")
    args = ap.parse_args()

    workspace = os.path.abspath(args.workspace)
    adapter = args.adapter
    if not adapter:
        found = sorted(glob.glob(os.path.expanduser(
            "~/.vscode/extensions/ms-vscode.cpptools-*/debugAdapters/bin/OpenDebugAD7.exe")))
        if not found:
            sys.exit("OpenDebugAD7.exe not found: is the C/C++ (ms-vscode.cpptools) extension installed in VS Code?")
        adapter = found[-1]

    settings = load_jsonc(os.path.join(workspace, ".vscode", "settings.json"))
    launch = load_jsonc(os.path.join(workspace, ".vscode", "launch.json"))
    config = resolve(launch["configurations"][0], workspace, settings)
    config.pop("preLaunchTask", None)          # the build is done separately
    print("launch.json : " + os.path.join(workspace, ".vscode", "launch.json"))
    print("config      : " + config["name"])
    print("program     : " + config["program"])
    if not os.path.exists(config["program"]):
        sys.exit("ELF not found; build first (scripts\\build.ps1)")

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
        ok("OpenOCD started, GDB connected, program loaded")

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

        # 1st stop: start of main()
        stopped = dap.wait_event("stopped", 60)
        tid, top = where(stopped)
        if top["name"].split("(")[0].strip() != "main":
            raise RuntimeError("stopped in '%s' instead of main()" % top["name"])
        ok("stopped at the start of main(): %s:%d" % (os.path.basename(top["source"]["path"]), top["line"]))

        # 2nd stop: breakpoint
        values = []
        for n in (1, 2):
            dap.request("continue", {"threadId": tid})
            stopped = dap.wait_event("stopped", 30)
            tid, top = where(stopped)
            if top["line"] != bp_line:
                raise RuntimeError("expected line %d, stopped at line %d (%s)" % (bp_line, top["line"], top["name"]))
            values.append(read_var(top["id"]))
            ok("breakpoint hit #%d: %s:%d  %s = %s" % (n, os.path.basename(top["source"]["path"]),
                                                       top["line"], args.watch, values[-1]))
        if values[0] == values[1]:
            raise RuntimeError("%s did not change (%s): program not running" % (args.watch, values[0]))

        # local variables (Variables view)
        scopes = dap.request("scopes", {"frameId": top["id"]})["body"]["scopes"]
        local = dap.request("variables", {"variablesReference": scopes[0]["variablesReference"]})
        names = ", ".join("%s=%s" % (v["name"], v["value"]) for v in local["body"]["variables"])
        ok("local variables read: " + names)

        # single step (Step Over, F10)
        dap.request("next", {"threadId": tid})
        stopped = dap.wait_event("stopped", 30)
        tid, top = where(stopped)
        if top["line"] <= bp_line:
            raise RuntimeError("line did not advance after the step (%d)" % top["line"])
        ok("single step (F10): %s:%d" % (os.path.basename(top["source"]["path"]), top["line"]))

        # remove the breakpoint, run, pause while running (Pause, F6)
        dap.request("setBreakpoints", {"source": {"path": bp_path}, "breakpoints": []})
        dap.request("continue", {"threadId": tid})
        time.sleep(1.5)
        dap.request("pause", {"threadId": tid})
        stopped = dap.wait_event("stopped", 30)
        tid, top = where(stopped)
        ok("paused while running (F6): %s()  %s = %s" % (top["name"].split("(")[0], args.watch, read_var(top["id"])))

        dap.request("disconnect", {"terminateDebuggee": True}, timeout=30)
        ok("session closed")
    except Exception as e:                                   # noqa: BLE001
        print("  [ERROR] " + str(e))
        print("  Details: " + log.name)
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
        print("  [ERROR] openocd.exe is still running")
        return 1
    ok("OpenOCD exited")
    print("F5 flow: %d/%d steps passed" % (len(steps), len(steps)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
