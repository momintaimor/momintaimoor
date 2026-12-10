import { readFile, writeFile } from 'node:fs/promises';

const dist = new URL('../dist/', import.meta.url);
const readAsset = (path) => {
  if (!/^\/?assets\/[A-Za-z0-9_.-]+\.(js|css)$/.test(path)) throw Error('Unexpected asset: ' + path);
  return readFile(new URL(path.replace(/^\//, ''), dist), 'utf8');
};
let html = (await readFile(new URL('index.html', dist),'utf8')).replace('<html lang="en">','<html lang="en" data-edition="offline">');
const script = /<script type="module" crossorigin src="([^"]+)"><\/script>/;
const styles = /<link rel="stylesheet" crossorigin href="([^"]+)">/;
const js = html.match(script), css = html.match(styles);
if (!js || !css) throw Error('Expected one JavaScript bundle and one stylesheet.');
const scriptBlock = (await readAsset(js[1])).replace(/<\/script/gi, "<\\/script");
const styleBlock = (await readAsset(css[1])).replace(/<\/style/gi, "<\\/style");
html = html.replace(js[0], () => '').replace(css[0], () => '')
  .replace('</head>', () => `<meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; img-src data:; connect-src 'none'">
<style>${styleBlock}</style>
</head>`)
  .replace('</body>', () => '<script type="module">' + scriptBlock + '</script>\n</body>');
await writeFile(new URL('../Play Halloweekend.html',import.meta.url),html);
