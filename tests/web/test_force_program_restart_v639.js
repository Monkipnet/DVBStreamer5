'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const vm = require('node:vm');
const {spawnSync} = require('node:child_process');
const actions = fs.readFileSync('src/http/HttpServerConfigActions.inc','utf8');
const api = fs.readFileSync('src/http/HttpServerTransport.inc','utf8');
const ui = fs.readFileSync('src/http/HttpServerWebUi.inc','utf8');
const script = actions.match(/R"restart\((.*?)\)restart"/s)?.[1];
assert.ok(script);
assert.ok(actions.includes('--timer-property=AccuracySec=100ms'));
assert.ok(actions.includes('restartScript.replace(pos, 2, service)'));
assert.ok(actions.includes('PROGRAM RESTART V641 REQUEST'));
assert.ok(actions.includes('executable("/usr/bin/systemctl", "/bin/systemctl")'));
assert.ok(actions.includes('executable("/usr/bin/systemd-run", "/bin/systemd-run")'));
assert.ok(actions.includes('executable("/usr/bin/timeout", "/bin/timeout")'));
assert.ok(actions.includes('substitute("/usr/bin/systemctl", systemctlPath)'));
assert.ok(actions.includes('substitute("/usr/bin/timeout", timeoutPath)'));
assert.ok(actions.includes('systemdRunPath + " --quiet --no-block --on-active=2s "'));
assert.ok(actions.includes('action=preflight-missing-executable'));
assert.ok(api.includes('res.set("X-DVBStreamer5-Generation", generation)'));
assert.ok(api.includes('apiKeyAttempt ||'));
// Execute the real helper shell logic with fake systemctl and timeout.
// No services are stopped in CI; test order, failure barrier and isolation.
const dir = fs.mkdtempSync(path.join(os.tmpdir(),'restart-v639-'));
try {
  // Emulate both usrmerged and split /usr installations, using only the
  // resolved executable path in the actual restart shell command.
  for (const layout of ['usr/bin','bin']) {
  const bin = path.join(dir,layout);
  fs.mkdirSync(bin,{recursive:true});
  const fake = path.join(bin,'systemctl');
  fs.writeFileSync(fake, '#!/bin/sh\nprintf "%s\\n" "$*" >> "$TRACE"\ncase "$*" in "--no-block stop "*) [ "$FAIL" != enqueue ];; "--kill-who=all "*) [ "$FAIL" != kill ];; "stop "*) [ "$FAIL" != stop ];; *) exit 0;; esac\n',{mode:0o755});
  const trace=path.join(dir,'trace');
  for (const unit of ['dvbstreamer5.service','dvbstreamer5@03.service']) {
    for (const fail of ['', 'enqueue', 'kill', 'stop']) {
      fs.writeFileSync(trace,'');
      const command=script.replaceAll('$1',unit).replaceAll('/usr/bin/systemctl',fake);
      const run=spawnSync('/bin/sh',['-c',command,'--',unit],{env:{...process.env,TRACE:trace,FAIL:fail}});
      const expected=['--no-block stop '+unit];
      if(fail!=='enqueue') expected.push('--kill-who=all --signal=SIGKILL kill '+unit,'stop '+unit);
      if(fail!=='enqueue'&&fail!=='stop') expected.push('--no-block start '+unit);
      assert.deepEqual(fs.readFileSync(trace,'utf8').trim().split('\n'),expected);
      assert.equal(run.status===0,fail!=='enqueue'&&fail!=='stop');
    }
  }
  }
} finally { fs.rmSync(dir,{recursive:true,force:true}); }
const body = ui.slice(ui.indexOf('async function restartProgram() {'),ui.indexOf('function mptsConfigOnly('));
async function check({post=true,change=true,networkError=false}={}) {
  let reloads=0,errors=0,reads=0;
  const button={disabled:false,textContent:'Restart'};
  const ctx={window:{confirm:()=>true,location:{reload:()=>++reloads}},
    document:{querySelector:()=>button},t:x=>x,caBackendUiText:(_r,e)=>e,
    AbortController, setTimeout:(fn,ms)=>{if(ms===500)fn();return 1;},clearTimeout:()=>{},
    fetch:async(url,options)=>{
      if(url==='/health')return {ok:true,headers:{get:()=>++reads>1&&change?'new':'old'}};
      assert.equal(url,'/api/restart-program');
      assert.equal(options.headers['X-Requested-With'],'DVBStreamer5');
      if(networkError)throw Error('connection closed');
      return {ok:post,status:post?200:503,json:async()=>post?{result:'restarting',scheduled:true}:{error:'systemd-run failed'}};
    },
    uiError:message=>{++errors;if(!post&&!networkError)assert.ok(message.includes('HTTP 503: systemd-run failed'));},console:{warn:()=>{}}};
  vm.createContext(ctx);vm.runInContext(body,ctx);await ctx.restartProgram();
  assert.equal(reloads,(post||networkError)&&change?1:0);
  assert.equal(errors,(post||networkError)&&change?0:1);
  assert.equal(button.disabled,false);
}
(async()=>{await check();await check({post:false});await check({change:false});await check({networkError:true});await check({networkError:true,change:false});
console.log('PASS V639 scoped forced restart, stop barrier and browser process verification');})().catch(e=>{console.error(e);process.exitCode=1;});
