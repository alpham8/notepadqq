// Notepadqq addition to CodeMirror; distributed under the MIT license, like CodeMirror.

(function(mod) {
  if (typeof exports == "object" && typeof module == "object") // CommonJS
    mod(require("../../lib/codemirror"), require("../clike/clike"));
  else if (typeof define == "function" && define.amd) // AMD
    define(["../../lib/codemirror", "../clike/clike"], mod);
  else // Plain browser env
    mod(CodeMirror);
})(function(CodeMirror) {
"use strict";

// HLSL, the shader language of Direct3D, as a configuration of the C-like mode.
function words(text) {
  var set = {};
  text.split(" ").forEach(function(word) { set[word] = true; });
  return set;
}

// The scalar types and their vector (float4) and matrix (float4x4) forms.
function numericTypes(scalars) {
  var names = [];
  scalars.forEach(function(scalar) {
    names.push(scalar);
    for (var rows = 1; rows <= 4; rows++) {
      names.push(scalar + rows);
      for (var columns = 1; columns <= 4; columns++)
        names.push(scalar + rows + "x" + columns);
    }
  });
  return names.join(" ");
}

CodeMirror.defineMIME("text/x-hlsl", {
  name: "clike",
  keywords: words("break case cbuffer tbuffer const continue default discard do else for if in inout out inline " +
    "return static struct switch typedef uniform volatile while register packoffset groupshared nointerpolation " +
    "linear centroid noperspective sample precise row_major column_major extern shared technique technique11 pass " +
    "compile namespace"),
  types: words(numericTypes(["bool", "int", "uint", "dword", "half", "float", "double", "min16float", "min10float",
      "min16int", "min12int", "min16uint"]) +
    " void vector matrix string sampler sampler1D sampler2D sampler3D samplerCUBE SamplerState " +
    "SamplerComparisonState Texture1D Texture1DArray Texture2D Texture2DArray Texture2DMS Texture2DMSArray " +
    "Texture3D TextureCube TextureCubeArray Buffer StructuredBuffer RWStructuredBuffer ByteAddressBuffer " +
    "RWByteAddressBuffer RWBuffer RWTexture1D RWTexture2D RWTexture3D AppendStructuredBuffer " +
    "ConsumeStructuredBuffer"),
  builtin: words("abs acos all any asin atan atan2 ceil clamp clip cos cosh cross ddx ddy degrees determinant " +
    "distance dot exp exp2 floor fmod frac lerp length log log10 log2 mad max min modf mul normalize pow radians " +
    "rcp reflect refract round rsqrt saturate sign sin sincos smoothstep sqrt step tan tanh transpose trunc"),
  blockKeywords: words("case do else for if switch while struct cbuffer tbuffer"),
  atoms: words("true false"),
  hooks: {
    // Preprocessor lines, such as #include and #define.
    "#": function(stream) {
      stream.skipToEnd();
      return "meta";
    }
  },
  modeProps: {fold: ["brace", "include"]}
});
});
