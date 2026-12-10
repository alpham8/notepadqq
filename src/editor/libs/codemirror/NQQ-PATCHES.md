# Notepadqq changes to CodeMirror

This directory holds CodeMirror 5.65.21 from the npm package `codemirror@5.65.21`
(integrity `sha512-6teYk0bA0nR3QP0ihGMoxuK…`, checked on 2026-12-10), with these changes:

- `addon/search/searchcursor.js`: `replace()` does not pass `origin` on to `replaceRange()`, as in Notepadqq's
  earlier CodeMirror (5.48.4-nqq).
- `addon/search/match-highlighter.js`: with `wordsOnly`, a selected word counts as a word if it consists of letters,
  marks, digits or `_` of any script, and only whole-word occurrences are highlighted (upstream: `\w` only, and
  matches inside other words too).
- `addon/fold/indent-fold.js`: comment lines indented deeper than the start line belong to the block, so a trailing
  comment is folded with it (upstream: comment lines are skipped).
- `mode/markdown/markdown.js`: inline HTML, a tag after other text on its line, ends with the tag as in CommonMark
  (upstream: it lasted until its element was closed, so the `<T>` of `ILogger<T>` kept the rest of the document in
  HTML mode); HTML at the start of a line still lasts until its last open element is closed.
- `mode/meta.js`: entries for the Notepadqq modes `m4` and `Makefile`.
- Added by Notepadqq: `addon/show-invisibles/`, `mode/m4/`, `mode/makefile/`, and the modes `mode/apache/`,
  `mode/batch/` and `mode/nix/` (simple modes), `mode/hlsl/` (a configuration of `clike`) and `mode/gdscript/` (a
  configuration of `python`).

`getHistoryGeneration()` used to be patched into the core. It is now added by `src/editor/app.js` with
`CodeMirror.defineExtension()`, so `lib/codemirror.js` is the unchanged upstream build.

To update: replace the directory with the new npm package, then apply the changes above again.
