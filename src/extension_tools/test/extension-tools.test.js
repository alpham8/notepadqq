// Tests for the extension tools (pack.js, readmanifest.js, install.js).
// Run with: node --test src/extension_tools/test/extension-tools.test.js
// Needs Node.js 18 or later; the end-to-end test also needs npm (set NPM to use a specific binary).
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

// Whether npm can be started; the end-to-end test is skipped otherwise.
function hasNpm() {
    return spawnSync(NPM, ['--version'], { encoding: 'utf8' }).status === 0;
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

// Packs a minimal extension, reads its manifest back and installs it, as an extension author and
// Notepadqq's "Install extension" dialog do.
test('pack.js, readmanifest.js and install.js work end to end', { skip: !hasNpm() && 'npm not found' }, (t) => {
    const workspace = temporaryDirectory(t);
    const project = path.join(workspace, 'project');
    const destination = path.join(workspace, 'extensions');
    fs.mkdirSync(project);
    fs.mkdirSync(destination);

    const manifest = {
        name: 'End to end test',
        unique_name: 'test.endtoend',
        version: '1.0.0',
        runtime: 'nodejs',
        main: 'index.js',
    };
    fs.writeFileSync(path.join(project, 'nqq-manifest.json'), JSON.stringify(manifest));
    fs.writeFileSync(path.join(project, 'index.js'), 'module.exports = 42;\n');
    // Hidden files must survive packing and installing, too.
    fs.writeFileSync(path.join(project, '.extension-settings'), 'hidden');
    fs.writeFileSync(
        path.join(project, 'package.json'),
        JSON.stringify({ name: 'nqq-end-to-end-test', version: '1.0.0', main: 'index.js' }));

    const packed = runTool('pack.js', [project, NPM], workspace);
    assert.strictEqual(packed.status, 0, packed.output);
    const packagePath = path.join(workspace, 'nqq-end-to-end-test-1.0.0.nqqext');
    assert.ok(fs.existsSync(packagePath), packed.output);

    const read = runTool('readmanifest.js', [packagePath]);
    assert.strictEqual(read.status, 0, read.output);
    assert.deepStrictEqual(JSON.parse(read.output), manifest);

    const installed = runTool('install.js', [packagePath, destination, NPM]);
    assert.strictEqual(installed.status, 0, installed.output);
    const extensionFolder = path.join(destination, 'test.endtoend');
    assert.strictEqual(fs.readFileSync(path.join(extensionFolder, 'index.js'), 'utf8'), 'module.exports = 42;\n');
    assert.deepStrictEqual(JSON.parse(fs.readFileSync(path.join(extensionFolder, 'nqq-manifest.json'))), manifest);
    assert.strictEqual(fs.readFileSync(path.join(extensionFolder, '.extension-settings'), 'utf8'), 'hidden');
});
