// Exercise the actual offline script with a minimal DOM test fixture.
const path = require('node:path');
const fs = require('node:fs');
const vm = require('node:vm');
const assert = require('node:assert/strict');

class Element {
  constructor(tag) { this.tag = tag; this.children = []; this.listeners = {}; this.attributes = {}; this.style = {}; this.textContent = ''; this.classList = {toggle: (_name, _on) => {}}; }
  append(...items) { this.children.push(...items); }
  replaceChildren(...items) { this.children = items; }
  setAttribute(name,val) { this.attributes[name] = val; }
  addEventListener(type,fn) { this.listeners[type] = fn; }
  click() { if (!this.disabled) this.listeners.click?.(); }
  querySelectorAll(name) { return this.children.filter(el=>el.tag===name); }
}
const base=path.resolve(__dirname,'..');
const body=fs.readFileSync(path.join(base,'index.html'),'utf8');
const nodes = Object.fromEntries([...body.matchAll(/\sid="([^"]+)"/g)].map(([,id])=>[id,new Element('node')]));
const ctx = vm.createContext({window:{}, document:{getElementById:id=>{assert.ok(nodes[id],id);return nodes[id];}, createElement:tag=>new Element(tag)}});
for(const js of [...body.matchAll(/<script defer src="([^"]+)"><\/script>/g)].map(([,file])=>file)){
  vm.runInContext(fs.readFileSync(path.join(base,js),'utf8'),ctx,{filename:js});
}
assert.match(nodes.result.textContent,/GET atlas\n→ seek offset \d+ · "interview"/);
assert.match(nodes.scenario.textContent,/10,000 rows · 128 lookups per run/);
assert.match(nodes.event.textContent,/16-byte tail/);
nodes.recover.click();
assert.match(nodes.event.textContent,/Truncated 16 incomplete tail bytes/);
nodes.keys.children.find(b=>b.textContent==='boreal').click();
assert.match(nodes.result.textContent,/not found/);
nodes.reset.click();
assert.match(nodes.event.textContent,/empty log and empty index/);
assert.ok(nodes.recover.disabled);
nodes.step.click();
nodes.keys.children.find(b=>b.textContent==='atlas').click();
assert.match(nodes.result.textContent,/"saved"/);
for(let i=0;i<4;i++)nodes.step.click();
nodes.recover.click();
assert.equal(nodes.index.children.length,2);
assert.match(nodes.result.textContent,/"interview"/);
console.log('Offline showcase: record playback, restart, lookup and native benchmark evidence passed.');
