const fs=require('fs'),vm=require('vm'),assert=require('assert').strict;
const src=fs.readFileSync('src/http/HttpServerWebUi.inc','utf8');
const code=src.slice(src.indexOf('function hardwareCiHexText('),src.indexOf('async function hardwareCiAllocationSummary('));
class Element {
  constructor(){this.isConnected=true;this.children=[];}
  append(...items){this.children.push(...items);}
  replaceChildren(){this.children=[];}
  setAttribute(){}
}
const calls=[],root=new Element();
let next,ready=false,active=false;
const api={document:{createElement:()=>new Element()},graphicsText:ru=>ru,
  clearTimeout(){},setTimeout(fn){next=fn;},
  async fetchJson(path,opt){
    const data=JSON.parse(opt.body);
    assert.equal(opt.headers['X-Requested-With'],'DVBStreamer5');
    assert.equal(data.adapter,4);assert.equal(data.slot,0);
    calls.push(data.action||'status');
    if(data.action==='prepare'){active=true;assert.equal(data.revision,'0');}
    if(data.action==='enter')assert.equal(data.revision,'42');
    return {configured:true,worker_active:active,mmi:{ready,revision:'42',state:{}},
      cam_information:{application_received:true,menu_text_hex:'3C623E',caids:[1540]}};
  }};
vm.runInNewContext(code,api);
(async()=>{
  api.hardwareCiMmiPanel(root,{adapter:4,device:0});
  await new Promise(setImmediate);
  assert.deepEqual(calls,['status']);
  const enter=root.children[1].children[0];
  assert.equal(enter.disabled,false);
  await enter.onclick();
  assert.deepEqual(calls,['status','prepare','status']);
  ready=true;await next();await next();
  assert.deepEqual(calls.slice(3),['status','enter','status']);
  assert(root.children[3].children.some(x=>x.textContent.includes('0x0604')));
  root.isConnected=false;await next();assert.equal(calls.length,6);
  console.log('MMI UI PASS');
})().catch(e=>{console.error(e);process.exitCode=1;});
