(() => {
  'use strict';
  const artifact = window.MiniDBEvidence;
  const by = id => document.getElementById(id);
  if (!artifact) { by('message').textContent='Native evidence did not load. Unzip the whole folder before opening index.html.';return; }
  const {demo,bench,platform}=artifact;
  let count=demo.trace.length,recovered=false,picked='atlas';
  const create=(tag,text)=>{const el=document.createElement(tag);if(text!==undefined)el.textContent=text;return el};
  const row=(cells)=>{const tr=create('tr');for(const t of cells)tr.append(create('td',String(t)));return tr};
  const format=n=>new Intl.NumberFormat('en-US').format(n);
  function current() {
    const index=new Map();
    for(const item of demo.trace.slice(0,count)) {if(item.op==='PUT') index.set(item.key,item);else index.delete(item.key);}
    return index;
  }
  function render() {
    const trace=by('trace');trace.replaceChildren();
    demo.trace.forEach((e,i)=> {
      const tr=row([e.offset,e.op,e.key,e.bytes]);
      if(i>=count)tr.className='pending';else if(i===count-1)tr.className='active';
      trace.append(tr);
    });
    const tail=row([demo.before.valid_bytes,recovered?'TRIMMED':'TORN TAIL','delta',demo.after.recovered_bytes]);
    tail.className='danger'+(count<demo.trace.length?' pending':'');
    trace.append(tail);
    const index=current();
    const target=by('index');target.replaceChildren();
    if (!index.size) target.append(row(['—','—','No live keys']));
    else [...index.entries()].sort(([a],[b])=>a.localeCompare(b)).forEach(([key,item])=>target.append(row([key,item.offset,item.value])));
    const msg = recovered
      ? `Native restart kept ${demo.after.keys} keys and ${demo.after.valid_bytes} valid bytes. Truncated ${demo.after.recovered_bytes} incomplete tail bytes. The second restart was clean.`
      : count===demo.trace.length
        ? `The file has ${demo.before.valid_bytes} committed bytes. An interrupted write adds an incomplete ${demo.after.recovered_bytes}-byte tail; it never enters the index.`
        : count ? `Applied record ${count}: ${demo.trace[count-1].op} ${demo.trace[count-1].key}.` : 'Start with an empty log and empty index.';
    by('event').textContent=msg;
    by('step').disabled=count===demo.trace.length;
    by('recover').disabled=count!==demo.trace.length||recovered;
    const value=index.get(picked);
    const outcome=recovered ? demo.lookup[picked] : (value?.value ?? null);
    by('result').textContent=outcome===null
      ? `GET ${picked}\n→ not found in the indexed records.`
      : `GET ${picked}\n→ seek offset ${value.offset} · "${outcome}"`;
    by('keys').querySelectorAll('button').forEach(b=>{b.setAttribute('aria-pressed',String(b.textContent===picked));b.classList.toggle('primary',b.textContent===picked);});
  }
  for(const key of Object.keys(demo.lookup)) {
    const b=create('button',key);b.type='button';b.addEventListener('click',()=>{picked=key;render();});by('keys').append(b);
  }
  by('reset').addEventListener('click',()=>{count=0;recovered=false;render();});
  by('step').addEventListener('click',()=>{if(count<demo.trace.length)count++;render();});
  by('recover').addEventListener('click',()=>{if(count===demo.trace.length)recovered=true;render();});
  const bars=by('bars');
  for(const [label,time,type] of [['Indexed read',bench.indexed_ms,''],['Sequential scan',bench.scan_ms,'scan']]) {
    const block=create('div');block.className='benchrow';
    const pair=create('div');pair.className='benchlabel';
    pair.append(create('span',label),create('strong',time.toFixed(3)+' ms'));
    const rail=create('div');rail.className='rail';
    const beam=create('div');beam.className='beam '+type;
    beam.style.width=Math.max(4,Math.log1p(time*20)/Math.log1p(Math.max(bench.scan_ms,bench.indexed_ms)*20)*100)+'%';
    rail.append(beam);block.append(pair,rail);bars.append(block);
  }
  by('ratio').textContent=(bench.scan_ms/bench.indexed_ms).toFixed(1)+'× slower to scan on this run';
  by('scenario').textContent=`${format(bench.rows)} rows · ${bench.lookups} lookups per run · ${bench.runs} measured runs`;
  by('method').textContent=bench.method;
  by('machine').textContent=`${format(bench.file_bytes)} bytes on disk. ${platform.os} · ${platform.cpu} · ${platform.compiler}, ${platform.flags}.`;
  render();
})();
