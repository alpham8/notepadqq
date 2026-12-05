// Tests for the extension tools (pack.js, readmanifest.js, install.js).
// Run with: node --test src/extension_tools/test/extension-tools.test.js
// Needs Node.js 18 or later.
'use strict';

const assert = require('node:assert');
const { spawnSync } = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const test = require('node:test');

const TOOLS_DIR = path.join(__dirname, '..');
const FIXTURES_DIR = path.join(__dirname, 'fixtures');
const NPM = process.env.NPM || 'npm';

// Runs one of the tools with the current Node.js binary and returns its exit code and output.
function runTool(script, args, cwd) {
    const result = spawnSync(process.execPath, [path.join(TOOLS_DIR, script), ...args], {
        cwd: cwd,
        encoding: 'utf8',
        timeout: 120000,
    });
    return { status: result.status, output: result.stdout + result.stderr };
}

// Creates a fresh temporary directory that is removed after the test.
function temporaryDirectory(t) {
    const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'nqq-ext-tools-'));
    t.after(() => fs.rmSync(directory, { recursive: true, force: true }));
    return directory;
}

// A package whose entries point outside the extension folder ("Zip Slip", CVE-2018-1002204 in adm-zip < 0.4.9)
// must be rejected before anything is written, and an existing installation must stay as it is.
test('install.js rejects archive entries that leave the extension folder', (t) => {
    const destination = temporaryDirectory(t);
    const existingInstallation = path.join(destination, 'test.zipslip');
    fs.mkdirSync(existingInstallation);
    fs.writeFileSync(path.join(existingInstallation, 'marker.txt'), 'previous version');

    const result = runTool('install.js', [path.join(FIXTURES_DIR, 'zip-slip.nqqext'), destination, NPM]);

    assert.notStrictEqual(result.status, 0, result.output);
    assert.ok(!fs.existsSync(path.join(destination, 'zip-slip-outside.txt')), 'entry "../" was written outside');
    assert.ok(!fs.existsSync(path.join(destination, 'zip-slip-nested.txt')), 'entry "sub/../../" was written outside');
    assert.strictEqual(fs.readFileSync(path.join(existingInstallation, 'marker.txt'), 'utf8'), 'previous version');
});
