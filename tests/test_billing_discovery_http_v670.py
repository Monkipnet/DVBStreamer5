#!/usr/bin/env python3
"""Actual executable, two isolated temporary instances, no tuner/stream starts."""
import base64
import concurrent.futures
import hashlib
import http.client
import json
import os
from pathlib import Path
import secrets
import re
import socket
import subprocess
import sys
import tempfile
import time

binary = Path(sys.argv[1]).resolve()
expected_version = re.search(r'kProgramVersion\s*=\s*"([^"]+)"', (Path(__file__).resolve().parents[1]/'src/AppVersion.h').read_text()).group(1)
legacy = secrets.token_hex(32)
password = secrets.token_hex(16)
basic = "Basic " + base64.b64encode(("admin:" + password).encode()).decode()
ADMIN = {"Authorization": basic, "X-Requested-With": "DVBStreamer5", "Content-Type": "application/json"}

def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]

def req(port, path, method="GET", headers=None, data=None, expect=200):
    con = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
    try:
        con.request(method, path, None if data is None else json.dumps(data), headers or {})
        resp = con.getresponse()
        payload = resp.read(1048577)
        assert resp.status == expect, (path, resp.status, expect)
        assert len(payload) <= 1048576
        if path.startswith("/api/billing") and resp.status == 200:
            assert "no-store" in resp.getheader("Cache-Control", "")
        return payload
    finally:
        con.close()

def start(directory, port, log):
    p = subprocess.Popen([str(binary)], cwd=directory, env={**os.environ,
        "DVBSTREAMER5_CONFIG_DIR": str(directory)}, stdout=log, stderr=log)
    try:
        deadline = time.monotonic() + 45
        while time.monotonic() < deadline:
            if p.poll() is not None:
                raise RuntimeError("test instance exited")
            try:
                if req(port, "/health") == b"Healthy":
                    return p
            except (OSError, http.client.HTTPException):
                time.sleep(.15)
        raise RuntimeError("instance did not start")
    except BaseException:
        stop(p)
        raise

def stop(p):
    if p.poll() is None:
        p.terminate()
        try:
            p.wait(timeout=5)
        except subprocess.TimeoutExpired:
            p.kill()
            p.wait(timeout=5)

def init(directory, port):
    directory.mkdir()
    cfg = {"login":"admin","password":password,"http_port":port,
           "stream_auth_api_key_sha256":hashlib.sha256(legacy.encode()).hexdigest(),
           "stream_auth_api_allowed_ips":"127.0.0.1",
           "streams":[{"id":"stream-test","name":"Test channel","tvg_id":"test.tv",
                       "input_uri":"udp://127.0.0.1:1234","output_type":"http",
                       "auto_start":False}]}
    (directory/"dvbstreamer5-config.json").write_text(json.dumps(cfg))

def enable(port):
    v = json.loads(req(port,"/api/billing-admin/rotate","POST",ADMIN,{}))
    key, instance = v["api_key"], v["instance_id"]
    req(port,"/api/billing-admin/save","POST",ADMIN,{"enabled":True,"allowed_ips":"127.0.0.1"})
    return key, instance

def health_batch(port, count):
    started = time.monotonic()
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as e:
        assert all(x == b"Healthy" for x in e.map(lambda _: req(port,"/health"), range(count)))
    return time.monotonic()-started

with tempfile.TemporaryDirectory(prefix="billing-http-v670-") as tmp:
    root=Path(tmp); a=root/"a"; b=root/"b"; pa=free_port(); pb=free_port()
    while pb==pa: pb=free_port()
    init(a,pa);init(b,pb)
    processes=[]
    try:
        with (root/"a.log").open("wb") as loga,(root/"b.log").open("wb") as logb:
            p=start(a,pa,loga);processes.append(p)
            q=start(b,pb,logb);processes.append(q)
            req(pa,"/api/billing/v1/capabilities",expect=404)
            assert not (a/"billing-discovery.json").exists()
            old_health=health_batch(pa,40)
            key, instance=enable(pa)
            h={"X-API-Key":key}
            cap=json.loads(req(pa,"/api/billing/v1/capabilities",headers=h))
            assert cap["api_version"]==1 and cap["instance_id"]==instance
            assert cap["program_version"]==expected_version
            channels=json.loads(req(pa,"/api/billing/v1/channels?limit=1",headers=h))
            assert channels["channels"]==[{"id":"stream-test","name":"Test channel","tvg_id":"test.tv",
                "outputs":["http"],"active":False,"authorization_required":False}]
            assert json.loads(req(pa,"/api/billing/v1/sessions",headers=h))["sessions"]==[]
            req(pa,"/api/state",headers=h,expect=403)
            req(pa,"/api/stream-auth/sessions",headers=h,expect=403)
            req(pa,"/api/stream-auth/sessions/disconnect","POST",h,{"session_id":"opaque"},expect=403)
            req(pa,"/api/billing-admin/settings",headers=h,expect=403)
            req(pa,"/api/billing/v1/capabilities",headers={"X-API-Key":legacy},expect=401)
            req(pa,"/api/stream-auth/sessions",headers={"X-API-Key":legacy})
            req(pb,"/api/billing/v1/capabilities",headers=h,expect=404)
            other, other_id=enable(pb)
            assert other_id!=instance
            req(pb,"/api/billing/v1/capabilities",headers=h,expect=401)
            assert json.loads(req(pb,"/api/billing/v1/capabilities",headers={"Authorization":"Bearer "+other}))["instance_id"]==other_id
            # Control-plane latency measurement under parallel discovery requests.
            # Busy responses are explicitly permitted, all health calls must work.
            with concurrent.futures.ThreadPoolExecutor(max_workers=2) as e:
                def load():
                    for _ in range(20):
                        c=http.client.HTTPConnection("127.0.0.1",pa,timeout=5)
                        try:
                            c.request("GET","/api/billing/v1/channels",headers=h)
                            r=c.getresponse();r.read()
                            assert r.status in (200,503)
                        finally:
                            c.close()
                f=e.submit(load)
                new_health=health_batch(pa,40)
                f.result()
            print("40 health requests disabled %.3fs; enabled with discovery %.3fs"%(old_health,new_health))
            assert p.poll() is None and q.poll() is None
            stop(p);processes.remove(p)
            p=start(a,pa,loga);processes.append(p)
            assert json.loads(req(pa,"/api/billing/v1/capabilities",headers=h))["instance_id"]==instance
            req(pa,"/api/billing-admin/revoke","POST",ADMIN,{})
            req(pa,"/api/billing/v1/capabilities",headers=h,expect=404)
            req(pa,"/api/stream-auth/sessions",headers={"X-API-Key":legacy})
            assert req(pa,"/health")==b"Healthy"
    finally:
        for p in processes: stop(p)
    print("V670 actual HTTP process and independent instances: PASS")
