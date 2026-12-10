// Notepadqq addition to CodeMirror; distributed under the MIT license, like CodeMirror.

(function(mod) {
  if (typeof exports == "object" && typeof module == "object") // CommonJS
    mod(require("../../lib/codemirror"), require("../../addon/mode/simple"));
  else if (typeof define == "function" && define.amd) // AMD
    define(["../../lib/codemirror", "../../addon/mode/simple"], mod);
  else // Plain browser env
    mod(CodeMirror);
})(function(CodeMirror) {
"use strict";

// Windows batch files: .bat and .cmd.
CodeMirror.defineSimpleMode("batch", {
  start: [
    {regex: /\s*@?rem\b.*/i, sol: true, token: "comment"},
    {regex: /\s*::.*/, sol: true, token: "comment"},
    {regex: /\s*:[\w.-]+/, sol: true, token: "def"},
    {regex: /"[^"]*"?/, token: "string"},
    // %VAR%, %~dp0, %1, %%i in a for loop, and !VAR! with delayed expansion.
    {regex: /%%~?[a-z]*[a-z]|%~[a-z]*\d|%\d|%[\w$#@.:~=,-]+%|![\w.-]+!/i, token: "variable-2"},
    {regex: /\b(?:if|else|for|in|do|goto|call|exit|setlocal|endlocal|shift|not|exist|defined|errorlevel|equ|neq|lss|leq|gtr|geq|nul)\b/i,
     token: "keyword"},
    {regex: /@?\b(?:echo|set|cd|chdir|pushd|popd|copy|xcopy|robocopy|move|del|erase|mkdir|md|rmdir|rd|ren|rename|type|pause|cls|start|title|color|choice|find|findstr|where|timeout|path|prompt|ver|vol|dir|attrib)\b/i,
     token: "builtin"},
    {regex: /[<>|&]+/, token: "operator"},
    {regex: /\b\d+\b/, token: "number"}
  ],
  meta: {lineComment: "rem "}
});

CodeMirror.defineMIME("text/x-batch", "batch");
});
