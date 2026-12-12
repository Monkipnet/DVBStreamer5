#!/usr/bin/env python3
"""Named install/update/uninstall acceptance, only on disposable hosted CI."""
import hashlib
import http.client
import json
import os
from pathlib import Path
import secrets
import socket
import subprocess
import sys
import tempfile
import time
import shutil

assert os.geteuid() == 0
assert os.environ.get("GITHUB_ACTIONS") == "true" and os.environ.get("RUNNER_ENVIRONMENT") == "github-hosted", "disposable GitHub-hosted runner required"
bundle = Path(sys.argv[1]).resolve()
prefix = "rc695-" + secrets.token_hex(4)
names = [prefix + "-" + c for c in "abc"]
def runtime(n): return Path("/opt") / ("DVBStreamer5-" + n)
def config(n): return Path("/etc/dvbstreamer5/instances") / n
def state(n): return Path("/var/lib/dvbstreamer5/instances") / n
def unit(n): return "dvbstreamer5@" + n + ".service"
def unitfile(n): return Path("/etc/systemd/system") / unit(n)
def command(args, ok=True, timeout=120):
    p = subprocess.run([str(x) for x in args], text=True, stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT, timeout=timeout)
    print(p.stdout, end="", flush=True)
    assert (p.returncode == 0) == ok, (args, p.returncode)
    return p.stdout
def system(*args): return command(["systemctl", *args])
def pid(n): return int(system("show", "-p", "MainPID", "--value", unit(n)).strip())
def port():
    with socket.socket() as s:
        s.bind(("127.0.0.1",0))
        return s.getsockname()[1]
def health(p):
    until=time.monotonic()+35
    while time.monotonic()<until:
        try:
            with_connection=http.client.HTTPConnection("127.0.0.1",p,timeout=2)
            try:
                with_connection.request("GET","/health")
                r=with_connection.getresponse()
                if r.status==200 and r.read()==b"Healthy": return
            finally: with_connection.close()
        except (OSError,http.client.HTTPException): pass
        time.sleep(.2)
    raise RuntimeError("instance unhealthy on port "+str(p))
def install(n,p,ok=True,src=bundle):
    command(["bash",src/"install.sh","--new","--name",n,"--port",p],ok)
def digest(path): return hashlib.sha256(path.read_bytes()).hexdigest()
def mark(n,slot):
    d=config(n)
    f=d/"hardware-ci-slots.json"
    f.write_text(json.dumps({"version":1,"entries":[{
        "adapter":4,"device":0,"slot":slot,"limit":1,"reserve":0,
        "route_allowed":False,"mmi_enabled":False}]}))
    (state(n)/"acceptance-marker").write_text(n)
    return digest(f)

for n in names:
    assert not any(p.exists() or p.is_symlink() for p in (runtime(n),config(n),state(n),unitfile(n)))
a,b,c=names
pa,pb,pc=port(),port(),port()
while len({pa,pb,pc})!=3: pa,pb,pc=port(),port(),port()
try:
    install(a,pa);health(pa);install(b,pb);health(pb)
    ha,hb=mark(a,0),mark(b,1)
    old_b=pid(b);assert old_b>0
    install(c,pb,False)
    assert not runtime(c).exists() and not config(c).exists()
    # Corrupted bundle must be refused before touching existing runtime.
    with tempfile.TemporaryDirectory(prefix="rc695-invalid-") as tmp:
        broken=Path(tmp)/"bundle"
        shutil.copytree(bundle,broken,symlinks=True)
        (broken/"VERSION").write_text("0.0.0\n")
        old_a=pid(a)
        command(["bash",broken/"install.sh","--update-instance","--name",a],False)
        assert pid(a)==old_a and pid(b)==old_b
    command(["bash",bundle/"install.sh","--update-instance","--name",a])
    health(pa);health(pb)
    assert pid(b)==old_b
    assert digest(config(a)/"hardware-ci-slots.json")==ha
    assert digest(config(b)/"hardware-ci-slots.json")==hb
    assert (state(a)/"acceptance-marker").read_text()==a
    command(["bash",runtime(a)/"uninstall.sh"])
    assert not runtime(a).exists() and not unitfile(a).exists()
    assert digest(config(a)/"hardware-ci-slots.json")==ha
    assert pid(b)==old_b;health(pb)
    install(c,pc);health(pc);hc=mark(c,2);old_c=pid(c)
    command(["bash",runtime(b)/"uninstall.sh","--purge-config"])
    assert not any(p.exists() for p in (runtime(b),config(b),state(b),unitfile(b)))
    assert digest(config(a)/"hardware-ci-slots.json")==ha
    assert digest(config(c)/"hardware-ci-slots.json")==hc
    assert pid(c)==old_c;health(pc)
    command(["bash",runtime(c)/"uninstall.sh","--purge-config"])
    assert not runtime(c).exists() and not config(c).exists()
    print("V695.1 actual named systemd install, update, collision, manifest, keep-config and scoped purge PASS",flush=True)
finally:
    # Only the unique names created by this disposable test may be cleaned.
    for n in names:
        subprocess.run(["systemctl","disable","--now",unit(n)],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,timeout=30)
        unitfile(n).unlink(missing_ok=True)
        for p in (runtime(n),config(n),state(n)):
            if p.is_dir() and not p.is_symlink(): shutil.rmtree(p)
    subprocess.run(["systemctl","daemon-reload"],check=False,timeout=30)
