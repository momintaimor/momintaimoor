export function inspect(input) {
  if (input.length>512) throw new Error('Enter at most 512 characters.');
  const tokens=[]; let i=0;
  while(i<input.length){
    if(/\s/.test(input[i])) {i++;continue;}
    const match=input.slice(i).match(/^(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?/);
    if(match){const value=Number(match[0]); if(!Number.isFinite(value))throw new Error('Non-finite number at column '+(i+1)+'.'); tokens.push({text:match[0],kind:'number',value,index:i}); i+=match[0].length; continue;}
    if('+-*/^()'.includes(input[i])){tokens.push({text:input[i],kind:input[i],index:i});i++;continue;}
    throw new Error('Unexpected character at column '+(i+1)+'.');
  }
  let t=0;
  const hit=(...kinds)=>kinds.includes(tokens[t]?.kind);
  const read=()=>tokens[t++];
  const error=(m)=>new Error(m+' at column '+((tokens[t]?.index??input.length)+1)+'.');
  const binary=(op,left,right)=>({label:op.text,left,right,index:op.index});
  function sum(){let n=product();while(hit('+','-')) {const o=read(); n=binary(o,n,product());}return n;}
  function product(){let n=sign();while(hit('*','/')) {const o=read();n=binary(o,n,sign());}return n;}
  function sign(){if(!hit('+','-'))return power();const o=read();return {label:'unary '+o.text,right:sign(),index:o.index};}
  function power(){const l=primary();if(!hit('^'))return l;const o=read();return binary(o,l,sign());}
  function primary(){if(hit('number')){const n=read();return {label:n.text,value:n.value};}
    if(hit('(')){read(); const n=sum();if(!hit(')'))throw error('Expected a closing parenthesis');read();return n;}
    throw error('Expected a number or opening parenthesis');}
  function value(n) {
    if(n.value!==undefined)return n.value;
    const right=value(n.right); const left=n.left?value(n.left):null;
    if(n.label==='/'&&right===0)throw new Error('Division by zero at column '+(n.index+1)+'.');
    let v;
    switch(n.label){case '+':v=left+right;break;case '-':v=left-right;break;case '*':v=left*right;break;case '/':v=left/right;break;case '^':v=left**right;break;case 'unary +':v=right;break;case 'unary -':v=-right;break;}
    if(!Number.isFinite(v))throw new Error('Non-finite or non-real result at column '+(n.index+1)+'.');
    return v;
  }
  const ast=sum();if(t<tokens.length)throw error('Unexpected token');
  const lines=[]; function walk(n,d){lines.push('  '.repeat(d)+n.label);if(n.left)walk(n.left,d+1);if(n.right)walk(n.right,d+1);}walk(ast,0);
  return {result:value(ast),tokens,tree:lines.join('\n')};
}
