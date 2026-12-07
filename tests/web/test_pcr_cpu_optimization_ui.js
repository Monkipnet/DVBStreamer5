'use strict';
// V10.8.485: protect broadcast UI and realtime CPU/PCR fixes from regression.
const fs=require('node:fs');
const assert=require('node:assert/strict');
const path=require('node:path');
const root=path.resolve(__dirname,'../..');
const read=(p)=>fs.readFileSync(path.join(root,p),'utf8');
const web=read('src/http/HttpServerWebUi.inc');
const server=read('src/HttpServer.cpp');
const codec=read('src/media/NativeCodecVendored.cpp');
const mux=read('src/media/NativeMpegTsMux.cpp');
const pipeline=read('src/media/NativeTranscoderPipeline.cpp');
const clock=read('src/media/PcrVbrSourceClock.h');
const pcm=read('src/media/NativeVideoProcessing.cpp');
const mediaTest=read('tests/test_media_core.cpp');

for(const obsolete of [
  'id="streamCbrPcrMode"',
  'id="streamDvbSourcePcrPacing"',
  'id="streamIpSourcePcrEnabled"',
  'id="streamIpSourcePcrRow"',
  'id="streamPcrSourcePll"'
])assert.ok(!web.includes(obsolete),'obsolete tile PCR control: '+obsolete);
assert.ok(!server.includes('injectSourcePcrTimelineUi('),
  'the HTTP server must not inject deprecated PCR editor fields');
for(const retained of [
  'id="streamBitrate"','id="streamCbrStartupMs"',
  'id="streamIpSourceClock"',
  'resolveIpSourceClockPreference(',
  'ip_source_pcr_passthrough: ipClock.enabled',
  'existingCbrStream?.dvb_source_pcr_pacing === true'
])assert.ok(web.includes(retained),'missing safe persistence: '+retained);
assert.ok(mux.includes('previous + 1ULL'),
  'duplicated source PTS/DTS must not add a nominal frame');
assert.ok(mediaTest.includes('repeatMux'),
  'native MPEG-TS mux duplicate/backwards PTS regression test missing');
assert.ok(pipeline.includes('retained_gop=') &&
          pipeline.includes('canKeepRecentGop') &&
          pipeline.includes('std::prev(latestIdr.base())'),
  'PES overflow must retain a decodable IDR-anchored suffix');
assert.ok(clock.includes('std::upper_bound') &&
          !clock.includes('right-1'),
  'PCR lookup must be logarithmic with valid deque iterators');
assert.ok(codec.includes('highComplexity = options_.preset == "quality"'),
  'fast/balanced OpenH264 presets should not unconditionally encode in high complexity');
assert.ok(pcm.includes('if (input.sampleRate == sampleRate && input.channels == channels)'),
  'PCM identity conversion should avoid floating-point resampling');
// V673: executable tests of the UI policy; no DOM or server required.
const vm=require('node:vm');
const decodeStart=web.indexOf('function decodeWisiCbrProfile(');
const decodeEnd=web.indexOf('function streamBitrateMode(',decodeStart);
const policyStart=web.indexOf('function ipSourceClockEligible(');
const policyEnd=web.indexOf('function updateOutputHints(',policyStart);
assert.ok(decodeStart>=0&&decodeEnd>decodeStart&&policyStart>=0&&policyEnd>policyStart);
const {ipSourceClockEligible:eligible,resolveIpSourceClockPreference:pref,encodeWisiCbrTargetBitrate:encode}=vm.runInNewContext(web.slice(decodeStart,decodeEnd)+web.slice(policyStart,policyEnd)+'\n({ipSourceClockEligible,resolveIpSourceClockPreference,encodeWisiCbrTargetBitrate});');
assert.ok(eligible('srt://source:8321','caller',false,true,true,false,7500));
assert.ok(eligible('http://source/live.ts','http-ts',false,true,true,false,7500));
for(const args of [
  ['dvb://adapter','auto',false,true,true,false,7500],
  ['https://source/live.m3u8','auto',false,true,true,false,7500],
  ['https://source/live','hls',false,true,true,false,7500],
  ['srt://source','caller',true,true,true,false,7500],
  ['srt://source','caller',false,false,true,false,7500],
  ['srt://source','caller',false,true,false,false,7500],
  ['srt://source','caller',false,true,true,true,7500]
])assert.equal(eligible(...args),false);
let p=pref(false,7500000,true,true);
assert.equal(p.enabled,true);assert.equal(p.mode,'fixed');
assert.equal(encode(7500,7500000,p.mode,3000),7500000);
p=pref(true,7500000,true,false);assert.equal(p.enabled,false);
p=pref(false,7500809,true,false);assert.equal(p.mode,'fixed');
assert.equal(encode(7500,7500809,p.mode,5000),7500709);
p=pref(true,7500809,false,false);assert.equal(p.enabled,true);assert.equal(p.mode,'source');
assert.equal(pref(undefined,undefined,true,false).enabled,false);
console.log('PASS realtime PCR/CPU and V673 per-tile source clock policy');
