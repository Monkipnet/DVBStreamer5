#!/usr/bin/env python3
"""RC1 smoke test: two extracted portable runtimes, no tuner or stream starts."""
import http.client
import json
import os
from pathlib import Path
import secrets
import shutil
import socket
import subprocess
import sys
import tempfile
import time

bundle = Path(sys.argv[1]).resolve()
password = secrets.token_hex(16)
route = "/api/hardware-ci/slot-policy"

def free_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]

def request(port, path, body=None, cookie=None, expect=(200,), requested=True):
    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
    headers = {"Content-Type":"application/json"}
    if requested:
        headers["X-Requested-With"] = "DVBStreamer5"
    if cookie:
        headers["Cookie"] = cookie
    try:
        conn.request("GET" if body is None else "POST", path,
                     None if body is None else json.dumps(body), headers)
        res = conn.getresponse()
        payload = res.read(10 * 1024 * 1024)
        assert res.status in expect, (path, res.status, expect, payload[:200])
        return payload, res.getheaders()
    finally:
        conn.close()

def login(port):
    _, headers = request(port, "/api/panel/login", {"login":"admin","password":password})
    return next(v.split(";",1)[0] for k,v in headers
                if k.lower()=="set-cookie" and v.startswith("dvbstreamer5_panel_session="))

def policy(port, cookie, body, expect=(200,)):
    payload, headers = request(port, route, body, cookie, expect)
    if expect == (200,):
        assert "no-store" in dict((k.lower(),v) for k,v in headers).get("cache-control","")
    return json.loads(payload)

def stop(proc):
    if proc.poll() is None:
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait(timeout=5)

def start(root, port, log):
    env = dict(os.environ, DVBSTREAMER5_CONFIG_DIR=str(root/"config"),
               DVBSTREAMER5_STATE_DIR=str(root/"state"),
               DVBSTREAMER5_EPG_CACHE_DIR=str(root/"state"/"epg"),
               DVBSTREAMER5_INSTANCE_ID=root.name,
               DVBSTREAMER5_CAM_TELEGRAM="0")
    proc = subprocess.Popen([str(root/"runtime"/"run.sh")],
                            cwd=root/"runtime", env=env, stdout=log, stderr=log)
    try:
        deadline = time.monotonic()+45
        while time.monotonic()<deadline:
            if proc.poll() is not None:
                raise RuntimeError("portable runtime exited")
            try:
                if request(port,"/health")[0]==b"Healthy":
                    return proc
            except (OSError,http.client.HTTPException):
                pass
            time.sleep(.15)
        raise RuntimeError("portable runtime did not become healthy")
    except BaseException:
        stop(proc)
        raise

def wait_file(path):
    until=time.monotonic()+10
    while time.monotonic()<until:
        if path.is_file():
            return
        time.sleep(.1)
    raise RuntimeError("archive not created: "+str(path))

def prepare(root,port):
    root.mkdir()
    shutil.copytree(bundle,root/"runtime",symlinks=True)
    (root/"config").mkdir()
    (root/"state"/"epg").mkdir(parents=True)
    (root/"config"/"dvbstreamer5-config.json").write_text(json.dumps({
        "login":"admin","password":password,"http_port":port,"streams":[]
    }))

with tempfile.TemporaryDirectory(prefix="dvb-ci-rc1-") as work:
    root=Path(work)
    a,b=root/"rc-a",root/"rc-b"
    pa,pb=free_port(),free_port()
    while pb==pa:
        pb=free_port()
    prepare(a,pa)
    prepare(b,pb)
    processes=[]
    try:
        with (root/"a.log").open("wb") as la,(root/"b.log").open("wb") as lb:
            p=start(a,pa,la);processes.append(p)
            q=start(b,pb,lb);processes.append(q)
            ca,cb=login(pa),login(pb)
            request(pa,route,{"action":"read"},expect=(401,403))
            request(pa,route,{"action":"read"},ca,expect=(401,403),requested=False)
            request(pb,route,{"action":"read"},ca,expect=(401,403))
            original=policy(pa,ca,{"action":"read"})
            other=policy(pb,cb,{"action":"read"})
            assert original["entries"]==other["entries"]==[]
            entry={"adapter":4,"device":0,"slot":0,"limit":2,"reserve":1,
                   "route_allowed":False,"mmi_enabled":False}
            saved=policy(pa,ca,{"action":"save","entries":[entry],
                                "expected":[],"maintenance_confirmed":True})
            assert saved["entries"]==[entry] and saved["restart_required"]
            assert saved["startup_entries"]==[]
            policy(pa,ca,{"action":"save","entries":[entry,entry],
                          "expected":[entry],"maintenance_confirmed":True},(400,))
            policy(pa,ca,{"action":"save","entries":[],
                          "expected":[],"maintenance_confirmed":True},(400,))
            assert policy(pb,cb,{"action":"read"})["entries"]==[]
            assert not (b/"config"/"hardware-ci-slots.json").exists()
            assert json.loads((a/"config"/"hardware-ci-slots.json").read_text())["entries"]==[entry]
            for instance in (a,b):
                wait_file(instance/"config"/"hardware-ci-history.json")
                assert json.loads((instance/"config"/"hardware-ci-history.json").read_text())["version"]==1
            for port,cookie in ((pa,ca),(pb,cb)):
                for endpoint,body in (
                    ("/api/hardware-ci/compatibility",{}),
                    ("/api/hardware-ci/monitoring",{}),
                    ("/api/hardware-ci/history",{"hours":24}),
                ):
                    request(port,endpoint,body,cookie)
            qualification="/api/hardware-ci/qualification"
            request(pa,qualification,{"action":"read"},expect=(401,403))
            request(pa,qualification,{"action":"start","duration_seconds":1},ca,expect=(400,))
            started=json.loads(request(pa,qualification,{"action":"start","duration_seconds":900},ca)[0])
            assert started["active"] and started["streams"]==[]
            request(pa,qualification,{"action":"start","duration_seconds":3600},ca,expect=(409,))
            assert not json.loads(request(pb,qualification,{"action":"read"},cb)[0])["active"]
            stopped=json.loads(request(pa,qualification,{"action":"stop"},ca)[0])
            assert stopped["state"]=="stopped" and not stopped["active"]
            assert not stopped["hardware_certification"] and not stopped["pcr_measurement_available"]
            stop(p);processes.remove(p)
            assert request(pb,"/health")[0]==b"Healthy"
            p=start(a,pa,la);processes.append(p)
            ca=login(pa)
            reloaded=policy(pa,ca,{"action":"read"})
            assert reloaded["startup_entries"]==[entry] and not reloaded["restart_required"]
            assert policy(pb,cb,{"action":"read"})["entries"]==[]
            assert q.poll() is None
        print("RC1 extracted portable: independent processes, CAM policy validation, restart and history isolation PASS")
    except BaseException:
        for name in ("a.log","b.log"):
            path=root/name
            if path.exists():
                print(name+": "+path.read_text(errors="replace")[-8000:],file=sys.stderr)
        raise
    finally:
        for proc in processes:
            stop(proc)
