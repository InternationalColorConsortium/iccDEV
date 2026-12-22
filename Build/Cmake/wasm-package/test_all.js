const assert = require('assert').strict;
const fs = require('fs');
const path = require('path');

async function test(name, factory, fn) {
  try {
    const mod = await factory({ noExitRuntime: true, noInitialRun: true, print: () => {}, printErr: () => {} });
    await fn(mod);
    console.log('  PASS: ' + name);
    return true;
  } catch (e) {
    console.log('  FAIL: ' + name + ': ' + e.message);
    return false;
  }
}

function getTestProfile() {
  const testPath = path.join(__dirname, 'test.icc');
  if (fs.existsSync(testPath)) {
    return new Uint8Array(fs.readFileSync(testPath));
  }
  // Generate minimal valid ICC v4 profile header (128 bytes + empty tag table)
  const buf = Buffer.alloc(132, 0);
  buf.writeUInt32BE(132, 0);         // Profile size
  buf.write('acsp', 36);             // Magic 'acsp'
  buf.writeUInt8(4, 8);              // Version 4.0
  buf.write('mntr', 12);             // Device class: monitor
  buf.write('RGB ', 16);             // Color space: RGB
  buf.write('XYZ ', 20);             // PCS: XYZ
  // PCS illuminant D50 at bytes 68-79
  buf.writeInt32BE(Math.round(0.9642 * 65536), 68);
  buf.writeInt32BE(Math.round(1.0000 * 65536), 72);
  buf.writeInt32BE(Math.round(0.8249 * 65536), 76);
  buf.writeUInt32BE(0, 128);         // Tag count: 0
  console.log('  (using generated minimal ICC profile for testing)');
  return new Uint8Array(buf);
}

function getClutTestProfile() {
  const testPath = path.join(__dirname, 'Testing', 'sRGB_v4_ICC_preference.icc');
  return new Uint8Array(fs.readFileSync(testPath));
}

(async () => {
  let pass = 0, fail = 0;
  const icc = getTestProfile();
  const clutIcc = getClutTestProfile();

  console.log('iccDEV WASM Tool Tests\n');

  // DumpProfile
  if (await test('IccDumpProfile', require('./IccDumpProfile/iccDumpProfile.js'), mod => {
    mod.FS.writeFile('t.icc', icc);
    mod.callMain(['t.icc', 'ALL']);
  })) pass++; else fail++;

  if (await test('IccDumpProfile (CLUT)', require('./IccDumpProfile/iccDumpProfile.js'), mod => {
    mod.FS.writeFile('clut.icc', clutIcc);
    mod.callMain(['clut.icc', 'ALL']);
  })) pass++; else fail++;

  // ToXml
  if (await test('IccToXml', require('./IccToXml/iccToXml.js'), mod => {
    mod.FS.writeFile('t.icc', icc);
    mod.callMain(['t.icc', 'out.xml']);
    const xml = mod.FS.readFile('out.xml', { encoding: 'utf8' });
    if (!xml.includes('IccProfile')) throw new Error('no XML output');
  })) pass++; else fail++;

  // ToJson
  if (await test('IccToJson', require('./IccToJson/iccToJson.js'), mod => {
    mod.FS.writeFile('t.icc', icc);
    mod.callMain(['t.icc', 'out.json']);
    const json = mod.FS.readFile('out.json', { encoding: 'utf8' });
    if (!json || json.length < 2) throw new Error('no JSON output');
  })) pass++; else fail++;

  // FromJson (generate JSON first, then convert back)
  if (await test('IccFromJson', require('./IccFromJson/iccFromJson.js'), async mod => {
    const toJson = await require('./IccToJson/iccToJson.js')({ noExitRuntime: true, noInitialRun: true, print: () => {}, printErr: () => {} });
    toJson.FS.writeFile('t.icc', icc);
    toJson.callMain(['t.icc', 'out.json']);
    const json = toJson.FS.readFile('out.json');
    mod.FS.writeFile('in.json', json);
    mod.callMain(['in.json', 'out.icc']);
    const result = mod.FS.readFile('out.icc');
    if (result.length < 100) throw new Error('output too small: ' + result.length);
  })) pass++; else fail++;

  // FromXml (generate XML first, then convert back)
  if (await test('IccFromXml', require('./IccFromXml/iccFromXml.js'), async mod => {
    const toXml = await require('./IccToXml/iccToXml.js')({ noExitRuntime: true, noInitialRun: true, print: () => {}, printErr: () => {} });
    toXml.FS.writeFile('t.icc', icc);
    toXml.callMain(['t.icc', 'out.xml']);
    const xml = toXml.FS.readFile('out.xml');
    mod.FS.writeFile('in.xml', xml);
    mod.callMain(['in.xml', 'out.icc']);
    const result = mod.FS.readFile('out.icc');
    if (result.length < 100) throw new Error('output too small: ' + result.length);
  })) pass++; else fail++;

  // RoundTrip
  if (await test('IccRoundTrip', require('./IccRoundTrip/iccRoundTrip.js'), mod => {
    mod.FS.writeFile('t.icc', icc);
    mod.callMain(['t.icc', '1', '0']);
  })) pass++; else fail++;

  // Exercise publication in the module's private filesystem.
  if (await test('IccSpecSepToTiff (RGBA split)', require('./IccSpecSepToTiff/iccSpecSepToTiff.js'), mod => {
    const input = path.join(__dirname, 'Testing', 'Spectral', 'rgb', 'rgba-u8.tif');
    mod.FS.writeFile('rgba.tif', fs.readFileSync(input));
    const status = mod.callMain(['--split', 'rgba.tif', 'bands']);
    if (status !== 0) throw new Error('split exited with status ' + status);
    for (let i = 1; i <= 4; ++i) {
      if (!mod.FS.stat('bands/band_' + i).size) throw new Error('empty band ' + i);
    }
  })) pass++; else fail++;

  // #3225: generate both profiles in MEMFS and exercise all six RGB orderings.
  const clut = file => fs.readFileSync(path.join(__dirname, 'Testing', 'CLUT', 'nonlinear15.' + file));
  const fields = s => s.trim().split(/\s+/).map(Number);
  const points = clut('txt').toString().trim().split(/\r?\n/).slice(3).map(fields);
  const orders = points.map(rgb => [0, 1, 2].sort((a, b) => rgb[a] - rgb[b]).join(''));
  let xmlProfile;
  for (const format of ['Xml', 'Json']) {
    const from = require('./IccFrom' + format + '/iccFrom' + format + '.js');
    if (await test('IccApplyNamedCmm (nonlinear15 from ' + format + ')', from, async mod => {
      assert.equal(points.length, 6);
      assert.equal(new Set(orders).size, 6);
      assert.ok(points.every(rgb => rgb.length === 3 && new Set(rgb).size === 3 && rgb.every(x => x > 0 && x < 1)));
      const input = format.toLowerCase();
      mod.FS.writeFile('in.' + input, clut(input));
      assert.equal(mod.callMain(['in.' + input, 'out.icc']), 0);
      const profile = mod.FS.readFile('out.icc');
      if (format === 'Xml') xmlProfile = profile;
      else assert.deepEqual(profile, xmlProfile);
      for (const mode of ['0', '1']) {
        const lines = [];
        const apply = await require('./IccApplyNamedCmm/iccApplyNamedCmm.js')({
          noInitialRun: true, noExitRuntime: true, print: line => lines.push(line)
        });
        apply.FS.writeFile('in.icc', profile);
        apply.FS.writeFile('rgb.txt', clut('txt'));
        assert.equal(apply.callMain(['rgb.txt', '3:10:14', mode, 'in.icc', '0']), 0);
        const header = lines.indexOf('; in.icc');
        assert.notEqual(header, -1);
        const [intent, request, heading, ...rows] = lines.slice(header + 1).filter(line => line.trim());
        assert.equal(intent, '; Requested intent: perceptual');
        const name = mode === '0' ? 'linear' : 'tetrahedral';
        assert.equal(request, '; Requested interpolation: ' + name + ' (' + mode + ')');
        const labels = Array.from({length: 15}, (_, i) => 'Out ' + (i + 1));
        assert.equal(heading.replace(/\s+/g, ' '), '; ' + labels.join(' ') + ' ; In R In G In B');
        assert.equal(rows.length, 6);
        rows.forEach((row, i) => {
          const [dst, src] = row.split(';').map(fields);
          assert.deepEqual(src, points[i]);
          const [r, g, b] = src;
          assert.equal(dst.length, 15);
          assert.equal(dst[0], mode === '0' ? r * g * b : Math.min(r, g, b));
          for (let j = 1; j < 15; j++) {
            const expected = 0.32 * r + 0.16 * g + 0.08 * b + 0.01 * j;
            assert.ok(Math.abs(dst[j] - expected) < 1e-7, 'mode ' + mode + ', row ' + (i + 1) + ', channel ' + (j + 1));
          }
        });
      }
    })) pass++; else fail++;
  }

  // Usage tests - tools that need multiple files, verify they load and print usage
  const usageTools = [
    ['IccApplyNamedCmm', 'IccApplyNamedCmm', 'iccApplyNamedCmm.js'],
    ['IccApplyProfiles', 'IccApplyProfiles', 'iccApplyProfiles.js'],
    ['IccApplySearch', 'IccApplySearch', 'iccApplySearch.js'],
    ['IccApplyToLink', 'IccApplyToLink', 'iccApplyToLink.js'],
    ['IccFromCube', 'IccFromCube', 'iccFromCube.js'],
    ['IccPawgReport', 'IccPawgReport', 'iccPawgReport.js'],
  ];
  for (const [name, dir, jsFile] of usageTools) {
    if (await test(name + ' (usage)', require('./' + dir + '/' + jsFile), mod => {
      try { mod.callMain([]); } catch (e) { if (e.name !== 'ExitStatus') throw e; }
    })) pass++; else fail++;
  }

  // V5DspObsToV4Dsp
  if (await test('IccV5DspObsToV4Dsp (usage)', require('./IccV5DspObsToV4Dsp/iccV5DspObsToV4Dsp.js'), mod => {
    try { mod.callMain([]); } catch (e) { if (e.name !== 'ExitStatus') throw e; }
  })) pass++; else fail++;

  // Image dump tools - usage tests
  for (const [name, dir, jsFile] of [
    ['IccTiffDump', 'IccTiffDump', 'iccTiffDump.js'],
    ['IccJpegDump', 'IccJpegDump', 'iccJpegDump.js'],
    ['IccPngDump', 'IccPngDump', 'iccPngDump.js'],
  ]) {
    if (await test(name + ' (usage)', require('./' + dir + '/' + jsFile), mod => {
      try { mod.callMain([]); } catch (e) { if (e.name !== 'ExitStatus') throw e; }
    })) pass++; else fail++;
  }

  console.log('\nResults: ' + pass + ' passed, ' + fail + ' failed out of ' + (pass + fail));
  process.exit(fail > 0 ? 1 : 0);
})();
