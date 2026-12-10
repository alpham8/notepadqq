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

// The Nix expression language: default.nix, flake.nix, configuration.nix.
CodeMirror.defineSimpleMode("nix", {
  start: [
    {regex: /#.*/, token: "comment"},
    {regex: /\/\*/, token: "comment", next: "comment"},
    {regex: /''/, token: "string", next: "indentedString"},
    {regex: /"/, token: "string", next: "string"},
    {regex: /\b(?:let|in|with|rec|inherit|if|then|else|assert|or)\b/, token: "keyword"},
    {regex: /\b(?:true|false|null)\b/, token: "atom"},
    {regex: /\b(?:import|builtins|derivation|throw|abort|map|toString|baseNameOf|dirOf|isNull|removeAttrs)\b/,
     token: "builtin"},
    // Paths and search paths: ./a/b, ~/x, /nix/store, <nixpkgs>.
    {regex: /(?:\.{1,2}|~)?\/[\w.+\-\/]+|<[\w.+\-\/]+>/, token: "string-2"},
    {regex: /[a-zA-Z][a-zA-Z0-9+\-.]*:\/\/[\w%\/?:@&=+$,\-.!~*']+/, token: "link"},
    {regex: /\d+(?:\.\d+)?/, token: "number"},
    {regex: /[A-Za-z_][\w'\-]*(?=\s*=[^=])/, token: "def"},
    {regex: /[A-Za-z_][\w'\-]*/, token: "variable"},
    {regex: /[=+\-*\/<>!&|?@:;.,]/, token: "operator"}
  ],
  string: [
    {regex: /\\./, token: "string"},
    {regex: /\$\{[^}]*\}/, token: "variable-2"},
    {regex: /"/, token: "string", next: "start"},
    {regex: /[^"\\$]+|\$/, token: "string"}
  ],
  indentedString: [
    // Escapes inside an indented string: two single quotes before $, a third quote or a backslash.
    {regex: /''(?:\$|'|\\.)/, token: "string"},
    {regex: /\$\{[^}]*\}/, token: "variable-2"},
    {regex: /''/, token: "string", next: "start"},
    {regex: /[^'$]+|'|\$/, token: "string"}
  ],
  comment: [
    {regex: /.*?\*\//, token: "comment", next: "start"},
    {regex: /.*/, token: "comment"}
  ],
  meta: {lineComment: "#", blockCommentStart: "/*", blockCommentEnd: "*/"}
});

CodeMirror.defineMIME("text/x-nix", "nix");
});
