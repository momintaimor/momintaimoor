import { inspect } from './parser.mjs';
const f=document.querySelector('form'), q=document.querySelector('#expr'), ans=document.querySelector('#answer'), tree=document.querySelector('#tree'), tokens=document.querySelector('#tokens');
function show(){
  try{const r=inspect(q.value);ans.textContent=String(r.result);ans.dataset.kind='result';tree.textContent=r.tree;tokens.replaceChildren(...r.tokens.map(t=>{const item=document.createElement('span');item.textContent=t.text;return item;}));}
  catch(e){ans.textContent=e.message;ans.dataset.kind='error';tree.textContent='—';tokens.replaceChildren();}
}
f.addEventListener('submit',e=>{e.preventDefault();show();});
for(const b of document.querySelectorAll('[data-example]'))b.onclick=()=>{q.value=b.dataset.example;show();};
show();
