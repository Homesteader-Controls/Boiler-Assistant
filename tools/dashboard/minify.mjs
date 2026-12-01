// Minifies and compresses the assembled dashboard page for
// tools/make_dashboard_gz.py.
// Usage: node minify.mjs <input.html> <output.html> <output.html.gz>
//
// The UNO R4 build has almost no flash to spare (about 200 bytes free in
// 3.4.0), so this squeezes hard while keeping behaviour: every <style> block
// is merged, in order, into one in <head>; every <script> block is merged, in
// order, into one before </body>; the merged script's top-level names are
// shortened and code nothing references is dropped; CSS rules are merged
// (clean-css level 2); and the page is compressed with Zopfli, which writes
// ordinary gzip that is about 3% smaller than gzip -9.
//
// That is only safe because of how the page is written, so it is checked:
// all page markup ends at </main> and only <style>/<script> blocks follow it,
// meaning every script already ran after the whole page was parsed. Names that
// HTML refers to by text (inline on*="..." handlers) are never shortened, and
// the page must not evaluate code from strings (eval, new Function).
import { readFileSync, writeFileSync } from "node:fs";
import { gzip } from "@gfx/zopfli";
import { minify } from "html-minifier-terser";

const [input, output, outputGz] = process.argv.slice(2);
if (!input || !output || !outputGz) {
  console.error("usage: node minify.mjs <input.html> <output.html> <output.html.gz>");
  process.exit(2);
}

function fail(message) {
  console.error(`minify.mjs: ${message}`);
  process.exit(1);
}

let html = readFileSync(input, "utf8");

if (/\beval\s*\(|new\s+Function\s*\(|set(Timeout|Interval)\s*\(\s*['"`]/.test(html)) {
  fail("the page evaluates code from strings; shortening top-level names would break it");
}

const tail = html.slice(html.lastIndexOf("</main>") + "</main>".length);
if (tail.replace(/<(script|style)>[\s\S]*?<\/\1>/g, "").trim() !== "</body></html>") {
  fail("expected only <style>/<script> blocks between </main> and </body>; merging would change behaviour");
}

function takeBlocks(tag) {
  const blocks = [];
  html = html.replace(new RegExp(`<${tag}>([\\s\\S]*?)</${tag}>`, "g"), (_, body) => {
    if (body.includes(`<${tag}`)) fail(`nested <${tag}> found`);
    blocks.push(body);
    return "";
  });
  if (new RegExp(`<${tag}[\\s>]`, "i").test(html)) fail(`a <${tag}> with attributes was not merged`);
  return blocks;
}

const styles = takeBlocks("style");
const scripts = takeBlocks("script");
// A newline and semicolon between scripts stop one block's last statement
// from running into the next one's first.
html = html
  .replace("</head>", `<style>${styles.join("\n")}</style></head>`)
  .replace("</body>", `<script>${scripts.join("\n;\n")}</script></body>`);

// Top-level names referenced from HTML attributes must keep their names.
const reserved = [...new Set([...html.matchAll(/\son[a-z]+="([A-Za-z_$][\w$]*)\(/g)].map(m => m[1]))];

const minified = await minify(html, {
  collapseWhitespace: true,
  collapseBooleanAttributes: true,
  removeComments: true,
  removeAttributeQuotes: true,
  removeOptionalTags: true,
  minifyCSS: { level: 2 },
  minifyJS: {
    mangle: { toplevel: true, reserved },
    compress: { toplevel: true, passes: 2 },
  },
});
writeFileSync(output, minified);

const compressed = await new Promise((resolve, reject) =>
  gzip(Buffer.from(minified, "utf8"), { numiterations: 15 }, (error, result) =>
    error ? reject(error) : resolve(result)));
writeFileSync(outputGz, compressed);
console.error(`merged ${styles.length} style and ${scripts.length} script blocks; kept names: ${reserved.join(", ") || "none"}`);
