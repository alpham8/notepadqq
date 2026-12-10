// Notepadqq addition to CodeMirror; distributed under the MIT license, like CodeMirror.

(function(mod) {
  if (typeof exports == "object" && typeof module == "object") // CommonJS
    mod(require("../../lib/codemirror"), require("../python/python"));
  else if (typeof define == "function" && define.amd) // AMD
    define(["../../lib/codemirror", "../python/python"], mod);
  else // Plain browser env
    mod(CodeMirror);
})(function(CodeMirror) {
"use strict";

// GDScript, the language of the Godot engine: Python's syntax with keywords of its own.
CodeMirror.defineMIME("text/x-gdscript", {
  name: "python",
  extra_keywords: ["func", "var", "const", "extends", "class_name", "signal", "export", "onready", "tool", "static",
    "enum", "match", "yield", "await", "preload", "setget", "breakpoint", "remote", "master", "puppet", "remotesync",
    "mastersync", "puppetsync", "self"],
  extra_builtins: ["Vector2", "Vector3", "Vector2i", "Vector3i", "Color", "Rect2", "Transform2D", "Transform3D",
    "Basis", "Quaternion", "Array", "Dictionary", "Node", "Node2D", "Node3D", "Resource", "print", "load", "range",
    "len", "instance_from_id", "is_instance_valid", "push_error", "push_warning"]
});
});
