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

// Apache HTTP Server configuration: httpd.conf, .htaccess and the files they include.
CodeMirror.defineSimpleMode("apache", {
  start: [
    {regex: /\s*#.*/, sol: true, token: "comment"},
    {regex: /\s*<\/?[A-Za-z]+/, sol: true, token: "tag"},
    {regex: />/, token: "tag"},
    // The first word of a line is the directive.
    {regex: /\s*[A-Za-z][\w-]*/, sol: true, token: "keyword"},
    {regex: /"(?:[^"\\]|\\.)*"?/, token: "string"},
    {regex: /%\{[\w:]+\}|\$\{\w+\}|\$\d/, token: "variable-2"},
    // Flags of RewriteRule and RewriteCond, such as [L,R=301].
    {regex: /\[[A-Za-z0-9_,=:|-]+\]/, token: "meta"},
    {regex: /\b(?:on|off|all|none|granted|denied)\b/i, token: "atom"},
    {regex: /\b\d+\b/, token: "number"}
  ],
  meta: {lineComment: "#"}
});

CodeMirror.defineMIME("text/x-apache-conf", "apache");
});
