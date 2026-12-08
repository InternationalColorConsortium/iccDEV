#!/usr/bin/env node
// regression.js - Testing/CreateAllProfiles.sh profile report
//
// Runs each declared profile conversion through a MEMFS-backed tool shim,
// continuing after individual failures and reporting their original status.
// Compares the resulting paths with the declared outputs and preserved inputs.
//
// Exit 0 = no findings; 3 = completed report with profile findings.
// All other nonzero statuses indicate an infrastructure failure.

const fs = require('fs');
const path = require('path');
const os = require('os');
const cp = require('child_process');

const PKG_ROOT = __dirname;
const TESTING = path.join(PKG_ROOT, 'Testing');
const stageColorSpace = process.argv.includes('--stage-colorspace');

if (!fs.existsSync(TESTING)) {
  console.error('regression.js: Testing/ missing from package');
  process.exit(1);
}
if (!fs.existsSync(path.join(TESTING, 'CreateAllProfiles.sh'))) {
  console.error('regression.js: Testing/CreateAllProfiles.sh missing');
  process.exit(1);
}

// 17 published tool dirs (mirrors stage.sh / test_all.js)
const TOOLS = [
  'iccDumpProfile', 'iccPawgReport', 'iccToXml', 'iccFromXml', 'iccToJson', 'iccFromJson',
  'iccRoundTrip', 'iccFromCube', 'iccApplyNamedCmm', 'iccApplyProfiles',
  'iccApplySearch', 'iccApplyToLink', 'iccTiffDump', 'iccJpegDump',
  'iccPngDump', 'iccSpecSepToTiff', 'iccV5DspObsToV4Dsp'
];

function pkgDirOf(tool) {
  return tool.charAt(0).toUpperCase() + tool.substring(1);
}

function findToolJs(tool) {
  const candidates = [
    path.join(PKG_ROOT, pkgDirOf(tool), tool + '.js'),
    path.join(PKG_ROOT, pkgDirOf(tool).toUpperCase(), tool + '.js'),
  ];
  for (const c of candidates) if (fs.existsSync(c)) return c;
  // Fallback: scan
  for (const e of fs.readdirSync(PKG_ROOT)) {
    const p = path.join(PKG_ROOT, e, tool + '.js');
    if (fs.existsSync(p)) return p;
  }
  return null;
}

const work = fs.mkdtempSync(path.join(os.tmpdir(), 'iccdev-regression-'));
const shimDir = path.join(work, 'shim');
fs.mkdirSync(shimDir, { recursive: true });

// Generate one PATH-resolvable shim per tool
const NODE_BIN = process.execPath;
for (const tool of TOOLS) {
  const js = findToolJs(tool);
  if (!js) {
    console.error(`regression.js: tool module not found: ${tool}`);
    process.exit(2);
  }
  const shim = `#!${NODE_BIN}
const path=require('path'),fs=require('fs');
async function main(){
  const factory=require(${JSON.stringify(js)});
  const argv=process.argv.slice(1);
  const m=await factory({noInitialRun:true,print:s=>process.stdout.write(s+'\\n'),printErr:s=>process.stderr.write(s+'\\n')});
  if(!m || !m.FS || typeof m.callMain !== 'function' ||
     ['mkdir','writeFile','readdir','lstat','isDir','isFile','readFile'].some(name=>typeof m.FS[name] !== 'function'))
    throw new Error('Invalid WASM module interface');
  const FS=m.FS, cwd=process.cwd();
  function mirrorIn(host,depth){
    if(depth>5)return;
    let st;try{st=fs.statSync(host);}catch{return;}
    if(st.isDirectory()){
      const rel=host==cwd?'/':path.relative(cwd,host).split(path.sep).join('/');
      const memdir='/'+rel.replace(/^\\//,'');
      try{FS.mkdir(memdir);}catch{}
      for(const e of fs.readdirSync(host)){
        if(e.startsWith('.'))continue;
        mirrorIn(path.join(host,e),depth+1);
      }
    } else if(st.isFile() && st.size<64*1024*1024){
      const rel=path.relative(cwd,host).split(path.sep).join('/');
      FS.writeFile('/'+rel,fs.readFileSync(host));
    }
  }
  function ensureParent(p){
    const parts=p.split('/').filter(Boolean); let cur='';
    for(let i=0;i<parts.length-1;i++){cur+='/'+parts[i];try{FS.mkdir(cur);}catch{}}
  }
  mirrorIn(cwd,0);
  const absOut=argv.slice(1).filter(a=>a.startsWith('/'));
  for(const a of absOut){ensureParent(a);}
  function snap(dir,o){
    for(const e of FS.readdir(dir)){
      if(e=='.'||e=='..')continue;
      const p=dir=='/'?'/'+e:dir+'/'+e;
      // Emscripten device/proc mounts are not profile files and cannot be read as files.
      if(p==='/dev'||p==='/proc')continue;
      const s=FS.lstat(p);
      if(FS.isDir(s.mode))snap(p,o);
      else if(FS.isFile(s.mode))o[p]=s.mtime;
    }
  }
  const before={};snap('/',before);
  try {
    process.exitCode = m.callMain(argv.slice(1));
  } catch (e) {
    if (e?.name !== 'ExitStatus' || !Number.isInteger(e.status)) throw e;
    process.exitCode = e.status;
  }
  const after={};snap('/',after);
  for(const p of Object.keys(after)){
    if(before[p]==after[p])continue;
    const buf=FS.readFile(p);
    let host;
    if(absOut.includes(p)){host=p;}
    else{const rel=p.replace(/^\\//,'');host=path.join(cwd,rel);}
    fs.mkdirSync(path.dirname(host),{recursive:true});fs.writeFileSync(host,Buffer.from(buf));
  }
}
// 125 is reserved for module or report-harness infrastructure failures.
main().catch(e=>{console.error(e);process.exit(125);});
`;
  const shimPath = path.join(shimDir, tool);
  fs.writeFileSync(shimPath, shim);
  fs.chmodSync(shimPath, 0o755);
}

// Copy Testing/ into a writable work dir
const testingWork = path.join(work, 'Testing');
cp.execFileSync('cp', ['-a', TESTING + '/.', testingWork + '/']);
// Strip CRLF from any *.sh (defensive - Windows checkouts)
function normalizeShellScripts(dir) {
  for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
    const file = path.join(dir, entry.name);
    if (entry.isDirectory()) {
      normalizeShellScripts(file);
    } else if (entry.isFile() && entry.name.endsWith('.sh')) {
      const contents = fs.readFileSync(file, 'utf8');
      const normalized = contents.replace(/\r(?=\n|$)/g, '');
      if (normalized !== contents) fs.writeFileSync(file, normalized);
    }
  }
}
normalizeShellScripts(testingWork);

const createAllProfiles = path.join(testingWork, 'CreateAllProfiles.sh');

function normalizeScriptDir(cwd, arg) {
  if (!arg || arg === '.') return cwd;
  let parts = cwd ? cwd.split('/') : [];
  for (const raw of arg.split('/')) {
    if (!raw || raw === '.') continue;
    if (raw === '..') parts.pop();
    else parts.push(raw);
  }
  return parts.join('/');
}

function collectInitialIccs(dir) {
  const files = new Set();
  function walkInitial(cur) {
    for (const e of fs.readdirSync(cur, { withFileTypes: true })) {
      const p = path.join(cur, e.name);
      if (e.isDirectory()) walkInitial(p);
      else if (e.isFile() && e.name.endsWith('.icc')) {
        files.add(path.relative(testingWork, p).split(path.sep).join('/'));
      }
    }
  }
  walkInitial(dir);
  return files;
}

function parseCreateAllProfiles(scriptPath, inherited) {
  const generated = inherited ? inherited.generated : new Set();
  const commands = inherited ? inherited.commands : [];
  const scriptDir = path.dirname(scriptPath);
  let cwd = inherited ? inherited.cwd : '';
  for (const line of fs.readFileSync(scriptPath, 'utf8').split('\n')) {
    const cd = line.match(/^\s*cd\s+([^;&|]+)/);
    if (cd) {
      const destination = cd[1].trim();
      // These variables point to the directory of the script being parsed.
      cwd = /^"\$(?:script_dir|hdr_dir)"$/.test(destination)
        ? path.relative(testingWork, scriptDir).split(path.sep).join('/')
        : normalizeScriptDir(cwd, destination);
      continue;
    }
    // #2328: CreateAllProfiles.sh delegates its HDR block to HDR/mkprofiles.sh
    // rather than repeating that generator's ten iccFromXml lines. This parser is
    // a third consumer of those lines, so it has to follow the call: without this
    // the ten HDR/BT2100*.icc are absent from expectedIccs, and the real run below
    // reports them as unexpected output.
    // The callee runs in a subshell, so its cd's do not leak back into cwd here.
    const nested = line.match(/^\s*(?:sh|bash)\s+(?:-[A-Za-z]+\s+)*(\S+\.sh)\s*$/);
    if (nested) {
      const nestedPath = path.join(testingWork, cwd, nested[1]);
      if (!fs.existsSync(nestedPath)) {
        throw new Error(`Profile generator script missing: ${nestedPath}`);
      }
      parseCreateAllProfiles(nestedPath, { generated, commands, cwd });
      continue;
    }
    const fromXml = line.match(/^\s*iccFromXml\s+(\S+)\s+(\S+)/);
    if (fromXml) {
      generated.add((cwd ? cwd + '/' : '') + fromXml[2]);
      commands.push({ cwd, input: fromXml[1], output: fromXml[2] });
    }
  }
  return { generated, commands };
}

const manifest = parseCreateAllProfiles(createAllProfiles);
if (!manifest.commands.length) throw new Error('Profile generator declares no conversions');
const expectedIccs = new Set(manifest.generated);

console.log('iccDEV WASM Profile Report: Testing/CreateAllProfiles.sh');
console.log(`  pkg root:  ${PKG_ROOT}`);
console.log(`  work dir:  ${work}`);

const env = Object.assign({}, process.env, {
  PATH: shimDir + path.delimiter + (process.env.PATH || '/usr/bin:/bin'),
});
const logPath = path.join(work, 'create.log');
const logFd = fs.openSync(logPath, 'w');
// Reuse the canonical cleanup, then invoke every conversion independently so
// one rejected profile does not prevent later profiles from being measured.
const child = cp.spawnSync('sh', ['CreateAllProfiles.sh', 'clean'], {
  cwd: testingWork, env, stdio: ['ignore', logFd, logFd],
});
if (child.error || child.signal || child.status !== 0) {
  fs.closeSync(logFd);
  console.error(`CreateAllProfiles.sh clean failed (exit ${child.status}, signal ${child.signal || 'none'})`);
  if (child.error) console.error(child.error.message);
  console.error(fs.readFileSync(logPath, 'utf8'));
  process.exit(1);
}
// Only ICCs that survive canonical cleanup are preserved inputs. Declared
// conversion outputs remain required even though they do not exist yet.
for (const rel of collectInitialIccs(testingWork)) expectedIccs.add(rel);
console.log(`  expected:  ${expectedIccs.size} .icc files`);
console.log('');
const failures = [];
for (const command of manifest.commands) {
  const args = [command.input, command.output];
  const result = cp.spawnSync(path.join(shimDir, 'iccFromXml'), args, {
    cwd: path.join(testingWork, command.cwd), env, encoding: 'utf8',
    maxBuffer: 64 * 1024 * 1024,
  });
  const label = `${command.cwd || '.'}: iccFromXml ${args.join(' ')}`;
  const output = (result.stdout || '') + (result.stderr || '');
  fs.writeSync(logFd, `${label}\n${output}\nExit status: ${result.status}\n`);
  if (result.error || result.signal || result.status === null || result.status === 125) {
    fs.closeSync(logFd);
    console.error(`Profile report infrastructure failure: ${label} (exit ${result.status}, signal ${result.signal || 'none'})`);
    if (output) process.stdout.write(output);
    if (result.error) console.error(result.error.message);
    process.exit(1);
  }
  if (result.status !== 0) {
    failures.push(label);
    console.log(`FAIL: ${label} (exit ${result.status}, signal ${result.signal || 'none'})`);
    if (output) process.stdout.write(output);
  }
}
fs.closeSync(logFd);
console.log(`Conversions: ${manifest.commands.length - failures.length} passed, ${failures.length} failed`);
console.log(`Tool output log: ${logPath}`);

// Count produced ICCs
const counts = {};
let total = 0;
const actualIccs = new Set();
function walk(dir) {
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    const p = path.join(dir, e.name);
    if (e.isDirectory()) walk(p);
    else if (e.isFile() && e.name.endsWith('.icc')) {
      const rel = path.relative(testingWork, path.dirname(p)) || '.';
      counts[rel] = (counts[rel] || 0) + 1;
      actualIccs.add(path.relative(testingWork, p).split(path.sep).join('/'));
      total++;
    }
  }
}
walk(testingWork);

console.log(`Result: ICC files present = ${total}  (expected ${expectedIccs.size})`);
console.log('Per-dir distribution:');
const dirs = Object.keys(counts).sort((a, b) => counts[b] - counts[a]);
for (const d of dirs) {
  console.log(`  ${String(counts[d]).padStart(4)}  ${d}`);
}

const missing = [...expectedIccs].filter(rel => !actualIccs.has(rel)).sort();
const unexpected = [...actualIccs].filter(rel => !expectedIccs.has(rel)).sort();
if (missing.length) {
  console.error(`\nFAIL: missing ${missing.length} expected ICC output(s):`);
  for (const rel of missing.slice(0, 50)) console.error(`  ${rel}`);
  if (missing.length > 50) console.error(`  ... ${missing.length - 50} more`);
}
if (unexpected.length) {
  console.error(`\nFAIL: found ${unexpected.length} unexpected ICC output(s):`);
  for (const rel of unexpected.slice(0, 50)) console.error(`  ${rel}`);
  if (unexpected.length > 50) console.error(`  ... ${unexpected.length - 50} more`);
}
if (failures.length || missing.length || unexpected.length) process.exit(3);
if (stageColorSpace) {
  const profiles = [...expectedIccs].filter(rel =>
    /^ColorSpace\/(SDR|HDR)\/[^/]+\.icc$/.test(rel)).sort();
  if (profiles.length !== 11) {
    console.error(`FAIL: expected 11 authored ColorSpace ICCs, found ${profiles.length}`);
    process.exit(1);
  }
  for (const rel of profiles) {
    fs.copyFileSync(path.join(testingWork, rel), path.join(TESTING, rel));
  }
  console.log(`Staged ${profiles.length} ColorSpace ICCs in Testing/`);
}
console.log('\nPASS: WASM declared profile conversions produced expected ICC outputs');
process.exit(0);
