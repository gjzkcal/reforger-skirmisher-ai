// Astro のビルドは、ページの中の切れたリンクや、見出しへのリンクの誤りを、エラーにしない。
// 日本語の見出しは、直すとリンク先の名前も変わるので、ビルドした後に、すべてのリンクの先を確かめる
import { readdirSync, readFileSync, statSync } from 'node:fs';
import { join, relative, sep } from 'node:path';
import config from './astro.config.mjs';

const dist = join(import.meta.dirname, 'dist');
const base = `${config.site}${config.base}/`;

const pages = new Map();
for (const file of readdirSync(dist, { recursive: true })) {
  if (!file.endsWith('.html')) continue;
  const path = relative(dist, join(dist, file)).split(sep).join('/').replace(/index\.html$/, '');
  pages.set(base + path, readFileSync(join(dist, file), 'utf8'));
}

let links = 0;
const broken = [];
for (const [url, html] of pages) {
  for (const [tag, href] of html.matchAll(/<(?:a|link|img|script)\b[^>]*?\s(?:href|src)="([^"]*)"/g)) {
    // Starlight は、404 のページにも、存在しない /404/ を指す canonical と alternate を付ける。読む人はたどらない
    if (url === `${base}404.html` && /\srel="(?:canonical|alternate)"/.test(tag)) continue;
    const target = new URL(href.replaceAll('&amp;', '&'), url);
    if (target.origin !== config.site) continue;
    links++;
    const id = decodeURIComponent(target.hash.slice(1));
    target.hash = '';
    const page = pages.get(target.href);
    // 末尾の / がないページへのリンクは、フォルダとしては存在するので、ファイルかどうかまで見る
    const isFile = target.href.startsWith(base) && statSync(join(dist, target.href.slice(base.length)), { throwIfNoEntry: false })?.isFile();
    if (!page && !isFile) broken.push(`${url}: ${href} (ページがない)`);
    else if (page && id && !page.includes(`id="${id}"`)) broken.push(`${url}: ${href} (見出しがない)`);
  }
}

// 1つも見つからないときは、ビルドの出力か、上の読み方が変わっている
if (links === 0) broken.push('リンクが1つも見つからない');
console.log(`ページ ${pages.size}、リンク ${links}、切れたもの ${broken.length}`);
if (broken.length) {
  console.error(broken.join('\n'));
  process.exit(1);
}
