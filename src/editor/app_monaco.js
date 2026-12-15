var editor;
var monacoModel;

var cleanVersionId = 0;
var currentVersionId = 0;
var forceDirty = false;

// ── Helpers ──

function isCleanOrForced() {
    return !forceDirty && currentVersionId === cleanVersionId;
}

function posToMonaco(line, ch) {
    return { lineNumber: line + 1, column: ch + 1 };
}

function posFromMonaco(pos) {
    return [pos.lineNumber - 1, pos.column - 1];
}

function rangeFromMonaco(range) {
    return { anchor: { line: range.startLineNumber - 1, ch: range.startColumn - 1 },
             head:   { line: range.endLineNumber - 1,   ch: range.endColumn - 1 } };
}

function offsetToPos(model, offset) {
    var p = model.getPositionAt(offset);
    return { line: p.lineNumber - 1, ch: p.column - 1 };
}

function posToOffset(model, line, ch) {
    return model.getOffsetAt({ lineNumber: line + 1, column: ch + 1 });
}

function editLines(fn) {
    var model = editor.getModel();
    var len = model.getLineCount();
    var edits = [];
    for (var i = 0; i < len; i++) {
        var line = model.getLineContent(i + 1);
        var newLine = fn(line);
        if (newLine !== line) {
            edits.push({
                range: new monaco.Range(i + 1, 1, i + 1, line.length + 1),
                text: newLine
            });
        }
    }
    if (edits.length > 0)
        model.pushEditOperations([], edits, function() { return null; });
}

// ── Search ──

function Search(regexStr, regexModifiers, forward) {
    var model = editor.getModel();
    var content = model.getValue();
    var searchRegex = new RegExp(regexStr, regexModifiers);
    var cursorPos = editor.getPosition();
    var cursorOffset = model.getOffsetAt(cursorPos);

    var match = null;
    var matchOffset = -1;
    var wrapped = false;

    if (forward) {
        var sub = content.substring(cursorOffset);
        var m = searchRegex.exec(sub);
        if (m) {
            matchOffset = cursorOffset + m.index;
            match = m;
        } else {
            wrapped = true;
            searchRegex.lastIndex = 0;
            m = searchRegex.exec(content);
            if (m) { matchOffset = m.index; match = m; }
        }
    } else {
        var lastM = null, lastOff = -1;
        searchRegex.lastIndex = 0;
        while ((m = searchRegex.exec(content)) !== null) {
            if (m.index < cursorOffset) { lastM = m; lastOff = m.index; }
            else break;
        }
        if (lastM) { matchOffset = lastOff; match = lastM; }
        else {
            wrapped = true;
            var rev = new RegExp(regexStr, regexModifiers);
            rev.lastIndex = 0;
            while ((m = rev.exec(content)) !== null) { lastM = m; lastOff = m.index; }
            if (lastM) { matchOffset = lastOff; match = lastM; }
        }
    }

    if (match) {
        var startPos = model.getPositionAt(matchOffset);
        var endPos = model.getPositionAt(matchOffset + match[0].length);
        editor.setSelection(new monaco.Range(startPos.lineNumber, startPos.column, endPos.lineNumber, endPos.column));
        editor.revealRangeInCenter(editor.getSelection());
        return {found: true, wrapped: wrapped};
    }
    return {found: false, wrapped: false};
}

function hasGroupReuseTokens(replacement) {
    return /\\([1-9])/g.test(replacement);
}

function applyReusedGroups(replacement, groups) {
    for (var i = 1; i < groups.length; i++) {
        replacement = replacement.replace(new RegExp("\\\\" + i, "g"), groups[i]);
    }
    replacement = replacement.replace(/\\([1-9])/g, "");
    return replacement;
}

var SearchMode = { PlainText: 1, SpecialChars: 2, Regex: 3 };

/* The matches of a regex as {start, end, match} offsets: in the selections with text in them if inSelection is set and
   there are any, else in the whole document. */
function findMatches(regexStr, regexModifiers, inSelection) {
    var model = editor.getModel();
    var content = model.getValue();
    var ranges = [];
    if (inSelection) {
        editor.getSelections().forEach(function(selection) {
            if (!selection.isEmpty())
                ranges.push({start: model.getOffsetAt(selection.getStartPosition()),
                             end: model.getOffsetAt(selection.getEndPosition())});
        });
    }
    if (ranges.length === 0)
        ranges.push({start: 0, end: content.length});

    // Without "g", exec() starts from the beginning every time and never ends once there is a match.
    var modifiers = regexModifiers.indexOf("g") === -1 ? regexModifiers + "g" : regexModifiers;
    var matches = [];
    ranges.forEach(function(range) {
        var regex = new RegExp(regexStr, modifiers);
        regex.lastIndex = range.start;
        var match;
        while ((match = regex.exec(content)) !== null && match.index + match[0].length <= range.end) {
            matches.push({start: match.index, end: match.index + match[0].length, match: match});
            // An empty match, such as ^, would be found again at the same place.
            if (match[0].length === 0)
                regex.lastIndex++;
        }
    });
    return matches;
}

function rangeOfMatch(found) {
    var model = editor.getModel();
    var start = model.getPositionAt(found.start);
    var end = model.getPositionAt(found.end);
    return new monaco.Range(start.lineNumber, start.column, end.lineNumber, end.column);
}

// ── Event handlers (throttled) ──

function onCursorActivity() {
    if (!onCursorActivity._throttled) {
        require(['libs/throttle-debounce/index'], function(thdb) {
            onCursorActivity._throttled = thdb.throttle(50, function() {
                UiDriver.sendMessage("J_EVT_CURSOR_ACTIVITY", getDocumentInfo());
            });
            onCursorActivity._throttled();
        });
    } else {
        onCursorActivity._throttled();
    }
}

function onChange() {
    currentVersionId++;
    if (!onChange._throttled) {
        require(['libs/throttle-debounce/index'], function(thdb) {
            onChange._throttled = thdb.throttle(50, function() {
                UiDriver.sendMessage("J_EVT_CONTENT_CHANGED");
                UiDriver.sendMessage("J_EVT_CLEAN_CHANGED", isCleanOrForced());
            });
            onChange._throttled();
        });
    } else {
        onChange._throttled();
    }
}

function getDocumentInfo() {
    var model = editor.getModel();
    var cursor = editor.getPosition();
    var sel = editor.getSelection();
    var selectedText = model.getValueInRange(sel);
    var map = {};
    map["cursor"] = [cursor.lineNumber - 1, cursor.column - 1];
    map["selections"] = [selectedText.split(/\r\n|\r|\n/).length, selectedText.length];
    map["content"] = [model.getLineCount(), model.getValue().length];
    return map;
}

// ── Message handlers ──

/* A large text arrives in blocks (C_CMD_ADD_VALUE_BLOCK); C_CMD_SET_VALUE brings the last one and sets the whole
   text in one step, as if it had come in one message. */
var pendingValueBlocks = [];

UiDriver.registerEventHandler("C_CMD_ADD_VALUE_BLOCK", function(msg, data, prevReturn) {
    pendingValueBlocks.push(data);
});

UiDriver.registerEventHandler("C_CMD_SET_VALUE", function(msg, data, prevReturn) {
    pendingValueBlocks.push(data);
    var value = pendingValueBlocks.join("");
    pendingValueBlocks = [];
    bookmarkDecorations.clear();
    editor.getModel().setValue(value);
});

UiDriver.registerEventHandler("C_FUN_GET_VALUE", function(msg, data, prevReturn) {
    return editor.getModel().getValue();
});

UiDriver.registerEventHandler("C_CMD_MARK_CLEAN", function(msg, data, prevReturn) {
    forceDirty = false;
    cleanVersionId = currentVersionId;
    UiDriver.sendMessage("J_EVT_CLEAN_CHANGED", isCleanOrForced());
});

UiDriver.registerEventHandler("C_CMD_MARK_DIRTY", function(msg, data, prevReturn) {
    forceDirty = true;
    UiDriver.sendMessage("J_EVT_CLEAN_CHANGED", isCleanOrForced());
});

UiDriver.registerEventHandler("C_FUN_IS_CLEAN", function(msg, data, prevReturn) {
    return isCleanOrForced();
});

UiDriver.registerEventHandler("C_FUN_GET_HISTORY_GENERATION", function(msg, data, prevReturn) {
    return currentVersionId;
});

UiDriver.registerEventHandler("C_CMD_SET_LANGUAGE", function(msg, data, prevReturn) {
    monaco.editor.setModelLanguage(editor.getModel(), data || "plaintext");
});

UiDriver.registerEventHandler("C_CMD_SET_INDENTATION_MODE", function(msg, data, prevReturn) {
    var opts = {};
    if (data.useTabs !== undefined) opts.insertSpaces = !data.useTabs;
    if (data.size !== undefined && data.size > 0) {
        opts.tabSize = data.size;
    }
    editor.getModel().updateOptions(opts);
});

UiDriver.registerEventHandler("C_FUN_GET_INDENTATION_MODE", function(msg, data, prevReturn) {
    var opts = editor.getModel().getOptions();
    return { useTabs: !opts.insertSpaces, size: opts.tabSize };
});

UiDriver.registerEventHandler("C_FUN_GET_SELECTIONS_TEXT", function(msg, data, prevReturn) {
    var sels = editor.getSelections() || [editor.getSelection()];
    var model = editor.getModel();
    var out = [];
    for (var i = 0; i < sels.length; i++) {
        out.push(model.getValueInRange(sels[i]));
    }
    return out.join("\n");
});

UiDriver.registerEventHandler("C_CMD_SET_SELECTIONS_TEXT", function(msg, data, prevReturn) {
    var text = data.text;
    var selectMode = undefined;
    if (data.select === "before") selectMode = monaco.SelectionDirection.LTR;
    else if (data.select === "selected") selectMode = monaco.SelectionDirection.RTL;

    var sels = editor.getSelections() || [editor.getSelection()];
    var model = editor.getModel();
    if (text.length === sels.length) {
        var edits = [];
        for (var i = 0; i < sels.length; i++) {
            edits.push({
                range: sels[i],
                text: text[i]
            });
        }
        model.pushEditOperations([], edits, function() { return sels; });
    } else {
        editor.executeEdits("setSelectionsText", [{
            range: model.getFullModelRange(),
            text: text.join("\n")
        }]);
    }
});

UiDriver.registerEventHandler("C_FUN_GET_SELECTIONS", function(msg, data, prevReturn) {
    var sels = editor.getSelections() || [editor.getSelection()];
    var out = [];
    for (var i = 0; i < sels.length; i++) {
        out.push(rangeFromMonaco(sels[i]));
    }
    return out;
});

UiDriver.registerEventHandler("C_CMD_SET_SELECTION", function(msg, data, prevReturn) {
    var from = posToMonaco(data[0], data[1]);
    var to = posToMonaco(data[2], data[3]);
    editor.setSelection(new monaco.Range(from.lineNumber, from.column, to.lineNumber, to.column));
});

UiDriver.registerEventHandler("C_FUN_GET_TEXT_LENGTH", function(msg, data, prevReturn) {
    return editor.getModel().getValue().length;
});

UiDriver.registerEventHandler("C_FUN_GET_LINE_COUNT", function(msg, data, prevReturn) {
    return editor.getModel().getLineCount();
});

UiDriver.registerEventHandler("C_FUN_GET_CURSOR", function(msg, data, prevReturn) {
    return posFromMonaco(editor.getPosition());
});

UiDriver.registerEventHandler("C_CMD_SET_CURSOR", function(msg, data, prevReturn) {
    editor.setPosition(posToMonaco(data[0], data[1]));
});

UiDriver.registerEventHandler("C_CMD_SET_RTL", function(msg, data, prevReturn) {
    // Monaco direction toggle not exposed; no-op
});

UiDriver.registerEventHandler("C_CMD_SET_LTR", function(msg, data, prevReturn) {
    // No-op
});

UiDriver.registerEventHandler("C_FUN_GET_SCROLL_POS", function(msg, data, prevReturn) {
    return [editor.getScrollLeft(), editor.getScrollTop()];
});

UiDriver.registerEventHandler("C_CMD_SET_SCROLL_POS", function(msg, data, prevReturn) {
    editor.setScrollLeft(data[0]);
    editor.setScrollTop(data[1]);
});

UiDriver.registerEventHandler("C_CMD_SELECT_ALL", function(msg, data, prevReturn) {
    editor.setSelection(editor.getModel().getFullModelRange());
});

UiDriver.registerEventHandler("C_CMD_UNDO", function(msg, data, prevReturn) {
    editor.getModel().undo();
});

UiDriver.registerEventHandler("C_CMD_REDO", function(msg, data, prevReturn) {
    editor.getModel().redo();
});

UiDriver.registerEventHandler("C_CMD_CLEAR_HISTORY", function(msg, data, prevReturn) {
    // Monaco has no clearHistory; no-op
});

UiDriver.registerEventHandler("C_CMD_SET_LINE_WRAP", function(msg, data, prevReturn) {
    editor.updateOptions({ wordWrap: data ? "on" : "off" });
});

UiDriver.registerEventHandler("C_CMD_SHOW_END_OF_LINE", function(msg, data, prevReturn) {
    editor.updateOptions({ renderWhitespace: data ? "all" : "selection" });
});

UiDriver.registerEventHandler("C_CMD_SHOW_WHITESPACE", function(msg, data, prevReturn) {
    editor.updateOptions({ renderWhitespace: data ? "all" : "selection" });
});

UiDriver.registerEventHandler("C_CMD_SHOW_INDENT_GUIDES", function(msg, data, prevReturn) {
    editor.updateOptions({ guides: { indentation: !!data } });
});

UiDriver.registerEventHandler("C_CMD_SHOW_WRAP_SYMBOL", function(msg, data, prevReturn) {
    // Monaco has no wrap symbol; it indents wrapped lines instead.
});

UiDriver.registerEventHandler("C_CMD_SET_FORWARDED_SHORTCUTS", function(msg, data, prevReturn) {
    // Not handled yet: Monaco keeps its own key bindings.
});

UiDriver.registerEventHandler("C_CMD_SET_COLUMN_RULERS", function(msg, data, prevReturn) {
    editor.updateOptions({ rulers: data || [] });
});

UiDriver.registerEventHandler("C_CMD_SET_TABS_VISIBLE", function(msg, data, prevReturn) {
    editor.updateOptions({ renderWhitespace: data ? "all" : "selection" });
});

UiDriver.registerEventHandler("C_FUN_SEARCH", function(msg, data, prevReturn) {
    return Search(data[0], data[1], data[2]);
});

UiDriver.registerEventHandler("C_FUN_REPLACE", function(msg, data, prevReturn) {
    var regexStr = data[0];
    var regexModifiers = data[1];
    var forward = data[2];
    var replacement = data[3];
    var searchMode = Number(data[4]);

    if (editor.getSelection() && !editor.getSelection().isEmpty()) {
        var sel = editor.getSelection();
        var selectedText = editor.getModel().getValueInRange(sel);
        if (searchMode === SearchMode.Regex && hasGroupReuseTokens(replacement)) {
            var searchRegex = new RegExp(regexStr, regexModifiers);
            var groups = searchRegex.exec(selectedText);
            if (groups !== null) {
                editor.executeEdits("replace", [{
                    range: sel,
                    text: applyReusedGroups(replacement, groups)
                }]);
            }
        } else {
            editor.executeEdits("replace", [{
                range: sel,
                text: replacement
            }]);
        }
    }

    return Search(regexStr, regexModifiers, forward);
});

UiDriver.registerEventHandler("C_FUN_REPLACE_ALL", function(msg, data, prevReturn) {
    var replacement = data[2];
    var hasReuse = hasGroupReuseTokens(replacement) && Number(data[3]) === SearchMode.Regex;
    var matches = findMatches(data[0], data[1], !!data[4]);
    // One edit for all matches keeps them in a single undo step.
    editor.pushUndoStop();
    editor.executeEdits("replaceAll", matches.map(function(found) {
        return {range: rangeOfMatch(found), text: hasReuse ? applyReusedGroups(replacement, found.match) : replacement};
    }));
    editor.pushUndoStop();
    return matches.length;
});

UiDriver.registerEventHandler("C_FUN_COUNT_MATCHES", function(msg, data, prevReturn) {
    return findMatches(data[0], data[1], !!data[2]).length;
});

UiDriver.registerEventHandler("C_FUN_SEARCH_SELECT_ALL", function(msg, data, prevReturn) {
    var selections = findMatches(data[0], data[1], !!data[2]).map(function(found) {
        var range = rangeOfMatch(found);
        return new monaco.Selection(range.startLineNumber, range.startColumn, range.endLineNumber, range.endColumn);
    });
    if (selections.length > 0)
        editor.setSelections(selections);
    return selections.length;
});

UiDriver.registerEventHandler("C_FUN_GET_LANGUAGES", function(msg, data, prevReturn) {
    return Languages.languages;
});

var _loadedThemes = {};

function loadTheme(name, callback) {
    if (_loadedThemes[name]) { callback(); return; }
    var s = document.createElement("script");
    s.src = "libs/monaco-addons/themes/" + name + ".js";
    s.onload = function() { _loadedThemes[name] = true; callback(); };
    s.onerror = callback;
    document.body.appendChild(s);
}

/**
 * Selection and link colors of the current Monaco theme, which Monaco publishes as CSS variables on the editor.
 */
function readMonacoAccentColors(themedElement) {
    var style = window.getComputedStyle(themedElement);

    return {
        selection: style.getPropertyValue("--vscode-editor-selectionBackground"),
        link: style.getPropertyValue("--vscode-textLink-foreground")
    };
}

UiDriver.registerEventHandler("C_CMD_SET_THEME", function(msg, data, prevReturn) {
    var name = data.name || "vs";
    if (_builtinThemes.indexOf(name) >= 0) {
        monaco.editor.setTheme(name);
        ScrollbarTheme.update(".monaco-editor");
        ThemeColors.report(".monaco-editor", readMonacoAccentColors);
    } else {
        loadTheme(name, function() {
            monaco.editor.setTheme(name);
            ScrollbarTheme.update(".monaco-editor");
            ThemeColors.report(".monaco-editor", readMonacoAccentColors);
        });
    }
});

UiDriver.registerEventHandler("C_CMD_SET_FONT", function(msg, data, prevReturn) {
    var fontSize = (data.size != "" && data.size > 0) ? ("font-size:" + (+data.size) + "px;") : "";
    // Escape backslashes, then every quote, so that any font name stays a single, valid CSS string.
    var escapedFamily = ('' + data.family).replace(/\\/g, "\\\\").replace(/'/g, "\\'");
    var fontFamily = data.family ? ("font-family:'" + escapedFamily + "';") : "";
    var lineHeight = (data.lineHeight != "" && data.lineHeight > 0) ? ("line-height:" + (+data.lineHeight) + "em;") : "";

    var styleTag = document.getElementById('userFont');
    if (styleTag) {
        styleTag.textContent = ".monaco-editor { " + fontFamily + fontSize + lineHeight + " }";
    } else {
        styleTag = document.createElement("style");
        styleTag.id = 'userFont';
        styleTag.textContent = ".monaco-editor { " + fontFamily + fontSize + lineHeight + " }";
        document.getElementsByTagName("head")[0].appendChild(styleTag);
    }
});

UiDriver.registerEventHandler("C_CMD_SET_LINE_NUMBERS_VISIBLE", function(msg, data, prevReturn) {
    editor.updateOptions({ lineNumbers: data ? "on" : "off" });
});

UiDriver.registerEventHandler("C_CMD_SET_OVERWRITE", function(msg, data, prevReturn) {
    // Monaco 0.52+ has overtype via editor.updateOptions({overtypeAfter: ...}) but not directly; no-op
});

UiDriver.registerEventHandler("C_CMD_SET_SMART_INDENT", function(msg, data, prevReturn) {
    editor.updateOptions({ autoIndent: data ? "full" : "none" });
    return data;
});

UiDriver.registerEventHandler("C_CMD_SET_FOCUS", function(msg, data, prevReturn) {
    editor.focus();
});

UiDriver.registerEventHandler("C_CMD_BLUR", function(msg, data, prevReturn) {
    document.activeElement.blur();
});

UiDriver.registerEventHandler("C_FUN_DETECT_INDENTATION_MODE", function(msg, data, prevReturn) {
    var model = editor.getModel();
    var len = model.getLineCount();
    var regexIndented = /^([ ]{2,}|[\t]+)[^ \t]+?/g;

    for (var i = 0; i < len && i < 100; i++) {
        var line = model.getLineContent(i + 1);
        var matches = regexIndented.exec(line);
        if (matches !== null) {
            if (line[0] === "\t") {
                return { found: true, useTabs: true, size: 0 };
            } else {
                var size = matches[1].length;
                if (size === 2 || size === 4 || size === 8) {
                    return { found: true, useTabs: false, size: size };
                } else {
                    return { found: false };
                }
            }
        }
        regexIndented.lastIndex = 0;
    }
    return { found: false };
});

UiDriver.registerEventHandler("C_CMD_DISPLAY_PRINT_STYLE", function(msg, data, prevReturn) {
    document.querySelector(".editor").classList.add("print");
});

UiDriver.registerEventHandler("C_CMD_DISPLAY_NORMAL_STYLE", function(msg, data, prevReturn) {
    document.querySelector(".editor").classList.remove("print");
});

UiDriver.registerEventHandler("C_FUN_GET_CURRENT_WORD", function(msg, data, prevReturn) {
    var pos = editor.getPosition();
    var word = editor.getModel().getWordAtPosition(pos);
    return word ? word.word : "";
});

UiDriver.registerEventHandler("C_CMD_DUPLICATE_LINE", function(msg, data, prevReturn) {
    editor.trigger("keyboard", "editor.action.copyLinesDownAction");
});

UiDriver.registerEventHandler("C_CMD_MOVE_LINE_UP", function(msg, data, prevReturn) {
    editor.trigger("keyboard", "editor.action.moveLinesUpAction");
});

UiDriver.registerEventHandler("C_CMD_MOVE_LINE_DOWN", function(msg, data, prevReturn) {
    editor.trigger("keyboard", "editor.action.moveLinesDownAction");
});

UiDriver.registerEventHandler("C_CMD_JOIN_LINES", function(msg, data, prevReturn) {
    editor.trigger("keyboard", "editor.action.joinLines");
});

/* Scrolls the view by data lines (negative: up) and leaves the cursor where it is. */
UiDriver.registerEventHandler("C_CMD_SCROLL_LINES", function(msg, data, prevReturn) {
    editor.setScrollTop(editor.getScrollTop() + data * editor.getOption(monaco.editor.EditorOption.lineHeight));
});

/* The multiple selection commands map to Monaco's own commands. */
var multipleSelectionCommands = {
    "C_CMD_EXTEND_COLUMN_SELECTION_UP": "cursorColumnSelectUp",
    "C_CMD_EXTEND_COLUMN_SELECTION_DOWN": "cursorColumnSelectDown",
    "C_CMD_EXTEND_COLUMN_SELECTION_LEFT": "cursorColumnSelectLeft",
    "C_CMD_EXTEND_COLUMN_SELECTION_RIGHT": "cursorColumnSelectRight",
    "C_CMD_ADD_CURSOR_ABOVE": "editor.action.insertCursorAbove",
    "C_CMD_ADD_CURSOR_BELOW": "editor.action.insertCursorBelow",
    "C_CMD_SPLIT_SELECTION_INTO_LINES": "editor.action.insertCursorAtEndOfEachLineSelected",
    "C_CMD_SELECT_NEXT_OCCURRENCE": "editor.action.addSelectionToNextFindMatch",
    "C_CMD_SELECT_ALL_OCCURRENCES": "editor.action.selectHighlights"
};

Object.keys(multipleSelectionCommands).forEach(function(message) {
    UiDriver.registerEventHandler(message, function(msg, data, prevReturn) {
        editor.trigger("notepadqq", multipleSelectionCommands[message], null);
    });
});

UiDriver.registerEventHandler("C_CMD_TOGGLE_LINE_COMMENT", function(msg, data, prevReturn) {
    editor.trigger("notepadqq", "editor.action.commentLine", null);
});

UiDriver.registerEventHandler("C_CMD_TOGGLE_BLOCK_COMMENT", function(msg, data, prevReturn) {
    editor.trigger("notepadqq", "editor.action.blockComment", null);
});

UiDriver.registerEventHandler("C_CMD_TRANSPOSE_LINE", function(msg, data, prevReturn) {
    var pos = editor.getPosition();
    var line = pos.lineNumber;
    if (line > 1) {
        var model = editor.getModel();
        var lineContent = model.getLineContent(line);
        var prevLineContent = model.getLineContent(line - 1);
        model.pushEditOperations(
            [],
            [
                { range: new monaco.Range(line - 1, 1, line - 1, prevLineContent.length + 1), text: lineContent + "\n" },
                { range: new monaco.Range(line, 1, line, lineContent.length + 1), text: prevLineContent }
            ],
            function() { return [new monaco.Selection(line, pos.column, line, pos.column)]; }
        );
    }
});

UiDriver.registerEventHandler("C_CMD_DELETE_LINE", function(msg, data, prevReturn) {
    editor.trigger("keyboard", "editor.action.deleteLines");
});

UiDriver.registerEventHandler("C_CMD_TRIM_LEADING_TRAILING_SPACE", function(msg, data, prevReturn) {
    editLines(function(x) { return x.trim(); });
});

UiDriver.registerEventHandler("C_CMD_TRIM_TRAILING_SPACE", function(msg, data, prevReturn) {
    editLines(function(x) { return x.replace(/\s+$/, ""); });
});

/* Adds a line break at the end of the document unless it ends with one; for insert_final_newline. */
UiDriver.registerEventHandler("C_CMD_ENSURE_FINAL_NEWLINE", function(msg, data, prevReturn) {
    var model = editor.getModel();
    var last = model.getLineCount();
    var end = model.getLineMaxColumn(last);
    if (end > 1)
        editor.executeEdits("finalNewline", [{range: new monaco.Range(last, end, last, end), text: model.getEOL()}]);
});

/* Bookmarks are decorations with a marker in the glyph margin; Monaco moves them with their lines. */
var bookmarkDecorations = null;

function bookmarkDecoration(lineNumber) {
    return {
        range: new monaco.Range(lineNumber, 1, lineNumber, 1),
        options: {
            glyphMarginClassName: "nqq-bookmark-glyph",
            stickiness: monaco.editor.TrackedRangeStickiness.NeverGrowsWhenTypingAtEdges
        }
    };
}

/* The bookmarked lines, 0-based and ascending; bookmarks that a deletion moved onto the same line count once. */
function bookmarkedLines() {
    var lines = [];
    bookmarkDecorations.getRanges().forEach(function(range) {
        var line = range.startLineNumber - 1;
        if (lines.indexOf(line) === -1)
            lines.push(line);
    });
    return lines.sort(function(a, b) { return a - b; });
}

function setBookmarkedLines(lines) {
    bookmarkDecorations.set(lines.map(function(line) { return bookmarkDecoration(line + 1); }));
}

function toggleBookmark(line) {
    var lines = bookmarkedLines();
    var index = lines.indexOf(line);
    if (index === -1)
        lines.push(line);
    else
        lines.splice(index, 1);
    setBookmarkedLines(lines);
}

/* Moves the cursor to the next bookmark after the cursor line, or the previous one before it, wrapping around. */
function jumpToBookmark(isForward) {
    var lines = bookmarkedLines();
    if (lines.length === 0)
        return;

    var current = editor.getPosition().lineNumber - 1;
    var target = isForward ? lines[0] : lines[lines.length - 1];
    for (var i = 0; i < lines.length; i++) {
        var line = isForward ? lines[i] : lines[lines.length - 1 - i];
        if (isForward ? line > current : line < current) {
            target = line;
            break;
        }
    }
    editor.setPosition(posToMonaco(target, 0));
    editor.revealLineInCenterIfOutsideViewport(target + 1);
}

UiDriver.registerEventHandler("C_CMD_TOGGLE_BOOKMARK", function(msg, data, prevReturn) {
    toggleBookmark(editor.getPosition().lineNumber - 1);
});

UiDriver.registerEventHandler("C_CMD_NEXT_BOOKMARK", function(msg, data, prevReturn) {
    jumpToBookmark(true);
});

UiDriver.registerEventHandler("C_CMD_PREVIOUS_BOOKMARK", function(msg, data, prevReturn) {
    jumpToBookmark(false);
});

UiDriver.registerEventHandler("C_CMD_CLEAR_BOOKMARKS", function(msg, data, prevReturn) {
    bookmarkDecorations.clear();
});

/* Replaces the bookmarks with the given lines (0-based); lines past the end of the document are left out. */
UiDriver.registerEventHandler("C_CMD_SET_BOOKMARKS", function(msg, data, prevReturn) {
    var lineCount = editor.getModel().getLineCount();
    setBookmarkedLines((data || []).filter(function(line) { return line >= 0 && line < lineCount; }));
});

UiDriver.registerEventHandler("C_FUN_GET_BOOKMARKS", function(msg, data, prevReturn) {
    return bookmarkedLines();
});

/* Spell checking. Misspelled words of the visible lines are decorations; words not asked about yet are queued and
   sent in one message shortly after. The answer (C_CMD_SET_SPELLING_RESULTS) redraws the decorations. Words with
   digits or underscores, single letters, and words with capitals after the first letter (camelCase, HTTP) are left
   alone, as on the CodeMirror page. */
var SPELL_WORD = /[\p{L}\p{M}\p{N}_]+(?:['’][\p{L}\p{M}\p{N}_]+)*/gu;
var SPELL_REQUEST_DELAY_MS = 100;
var SPELL_REQUEST_MAX_WORDS = 1000;
var SPELL_REDRAW_DELAY_MS = 50;
var spellCheck = {enabled: false, language: "", known: Object.create(null), queue: [], timer: null, redraw: null};
var spellDecorations = null;

function isWordToCheck(word) {
    return word.length > 1 && !/[\p{N}_]/u.test(word) && !/\p{Lu}/u.test(word.slice(1));
}

function sendQueuedWords() {
    spellCheck.timer = null;
    while (spellCheck.queue.length > 0) {
        var words = spellCheck.queue.splice(0, SPELL_REQUEST_MAX_WORDS);
        UiDriver.sendMessage("J_EVT_SPELL_CHECK_WORDS", {language: spellCheck.language, words: words});
    }
}

/* Queues a word met for the first time; null in known marks it as asked, so that it is sent only once. */
function queueWord(word) {
    spellCheck.known[word] = null;
    spellCheck.queue.push(word);
    if (spellCheck.timer === null)
        spellCheck.timer = setTimeout(sendQueuedWords, SPELL_REQUEST_DELAY_MS);
}

/* Underlines the misspelled words of the visible lines and queues the ones not asked about yet. */
function redrawSpelling() {
    spellCheck.redraw = null;
    if (!spellCheck.enabled) {
        spellDecorations.clear();
        return;
    }

    var model = editor.getModel();
    var decorations = [];
    editor.getVisibleRanges().forEach(function(range) {
        for (var line = range.startLineNumber; line <= range.endLineNumber; line++) {
            var text = model.getLineContent(line);
            var match;
            SPELL_WORD.lastIndex = 0;
            while ((match = SPELL_WORD.exec(text)) !== null) {
                var word = match[0];
                if (!isWordToCheck(word))
                    continue;
                var known = spellCheck.known[word];
                if (known === undefined)
                    queueWord(word);
                else if (known === false)
                    decorations.push({range: new monaco.Range(line, match.index + 1, line, match.index + 1 + word.length),
                                      options: {inlineClassName: "nqq-spell-error"}});
            }
        }
    });
    spellDecorations.set(decorations);
}

function scheduleSpellingRedraw() {
    if (spellCheck.redraw === null)
        spellCheck.redraw = setTimeout(redrawSpelling, SPELL_REDRAW_DELAY_MS);
}

/* Switches spell checking for this document; data is {enabled, language}. Another language forgets the answers. */
UiDriver.registerEventHandler("C_CMD_SET_SPELL_CHECK", function(msg, data, prevReturn) {
    var language = data.language || "";
    if (language !== spellCheck.language) {
        spellCheck.known = Object.create(null);
        spellCheck.queue = [];
    }
    spellCheck.language = language;
    spellCheck.enabled = Boolean(data.enabled) && language !== "";
    redrawSpelling();
});

/* The answer to J_EVT_SPELL_CHECK_WORDS, or a word added to the personal dictionary: {language, misspelled, correct}. */
UiDriver.registerEventHandler("C_CMD_SET_SPELLING_RESULTS", function(msg, data, prevReturn) {
    if (data.language !== spellCheck.language)
        return;

    (data.misspelled || []).forEach(function(word) { spellCheck.known[word] = false; });
    (data.correct || []).forEach(function(word) { spellCheck.known[word] = true; });
    redrawSpelling();
});

/* The misspelled word at a point of the window (CSS pixels): {word, from: [line, ch], to: [line, ch]}, or an empty
   object if there is none, for the context menu. */
UiDriver.registerEventHandler("C_FUN_GET_MISSPELLED_WORD_AT", function(msg, data, prevReturn) {
    if (!spellCheck.enabled)
        return {};

    var target = editor.getTargetAtClientPoint(data[0], data[1]);
    if (!target || !target.position)
        return {};
    var position = target.position;
    var text = editor.getModel().getLineContent(position.lineNumber);
    var column = position.column - 1;
    var match;
    SPELL_WORD.lastIndex = 0;
    while ((match = SPELL_WORD.exec(text)) !== null) {
        var start = match.index;
        var end = start + match[0].length;
        if (column >= start && column <= end && spellCheck.known[match[0]] === false)
            return {word: match[0], from: [position.lineNumber - 1, start], to: [position.lineNumber - 1, end]};
        if (start > column)
            break;
    }
    return {};
});

/* Linked views ("Clone to Other View"): while linked, the page reports its edits, and applies the edits of the other
   view without reporting them back. Monaco reports the changes of one edit against the document before it, ordered
   from the end, so applying them as one edit reproduces it. */
var linkedView = {reportsChanges: false, applying: false};

function onLinkedContentChange(event) {
    if (!linkedView.reportsChanges || linkedView.applying)
        return;
    UiDriver.sendMessage("J_EVT_CHANGES", event.changes.map(function(change) {
        var range = change.range;
        return {range: [range.startLineNumber, range.startColumn, range.endLineNumber, range.endColumn],
                text: change.text};
    }));
}

UiDriver.registerEventHandler("C_CMD_SET_CHANGE_REPORTING", function(msg, data, prevReturn) {
    linkedView.reportsChanges = Boolean(data);
});

/* Starts reporting edits and returns the text, in one step, so that every edit is either in the text or reported. */
UiDriver.registerEventHandler("C_FUN_START_CHANGE_REPORTING", function(msg, data, prevReturn) {
    linkedView.reportsChanges = true;
    return editor.getModel().getValue();
});

UiDriver.registerEventHandler("C_CMD_APPLY_CHANGES", function(msg, data, prevReturn) {
    linkedView.applying = true;
    try {
        editor.executeEdits("clone", data.map(function(change) {
            var r = change.range;
            return {range: new monaco.Range(r[0], r[1], r[2], r[3]), text: change.text, forceMoveMarkers: true};
        }));
    } finally {
        linkedView.applying = false;
    }
});

/* Macro playback: types text or presses a key as the user did when recording. Monaco's key bindings need the editor
   to have the focus, so the usual cursor and editing keys run their command directly; other keys go to Monaco's
   input as a keydown event. This page hands no shortcuts back, so the answer is always empty. */
var MACRO_KEY_COMMANDS = {
    "ArrowLeft": ["cursorLeft", "cursorLeftSelect", "cursorWordStartLeft", "cursorWordStartLeftSelect"],
    "ArrowRight": ["cursorRight", "cursorRightSelect", "cursorWordEndRight", "cursorWordEndRightSelect"],
    "ArrowUp": ["cursorUp", "cursorUpSelect", "scrollLineUp", "scrollLineUp"],
    "ArrowDown": ["cursorDown", "cursorDownSelect", "scrollLineDown", "scrollLineDown"],
    "Home": ["cursorHome", "cursorHomeSelect", "cursorTop", "cursorTopSelect"],
    "End": ["cursorEnd", "cursorEndSelect", "cursorBottom", "cursorBottomSelect"],
    "PageUp": ["cursorPageUp", "cursorPageUpSelect", "cursorPageUp", "cursorPageUpSelect"],
    "PageDown": ["cursorPageDown", "cursorPageDownSelect", "cursorPageDown", "cursorPageDownSelect"],
    "Backspace": ["deleteLeft", "deleteLeft", "deleteWordLeft", "deleteWordLeft"],
    "Delete": ["deleteRight", "deleteRight", "deleteWordRight", "deleteWordRight"],
    "Tab": ["tab", "outdent", "tab", "outdent"]
};

UiDriver.registerEventHandler("C_FUN_PLAY_KEY", function(msg, data, prevReturn) {
    if (data.text !== undefined) {
        editor.trigger("keyboard", "type", {text: data.text});
        return "";
    }

    var plain = !data.ctrl && !data.alt && !data.meta;
    if (data.key === "Enter" && plain) {
        editor.trigger("keyboard", "type", {text: "\n"});
        return "";
    }
    var commands = MACRO_KEY_COMMANDS[data.key];
    if (commands && !data.alt && !data.meta) {
        editor.trigger("keyboard", commands[(data.ctrl ? 2 : 0) + (data.shift ? 1 : 0)], null);
        return "";
    }

    editor.focus();
    var event = new KeyboardEvent("keydown", {key: data.key, code: data.code, ctrlKey: data.ctrl, shiftKey: data.shift,
                                              altKey: data.alt, metaKey: data.meta, bubbles: true, cancelable: true});
    Object.defineProperty(event, "keyCode", {get: function() { return data.keyCode; }});
    Object.defineProperty(event, "which", {get: function() { return data.keyCode; }});
    editor.getDomNode().querySelector("textarea").dispatchEvent(event);
    return "";
});

/* Replaces a range of the document; data is [fromLine, fromCh, toLine, toCh, text]. */
UiDriver.registerEventHandler("C_CMD_REPLACE_RANGE", function(msg, data, prevReturn) {
    var from = posToMonaco(data[0], data[1]);
    var to = posToMonaco(data[2], data[3]);
    editor.executeEdits("notepadqq", [{range: new monaco.Range(from.lineNumber, from.column, to.lineNumber, to.column),
                                       text: data[4]}]);
});

/* A click in the glyph margin, left of the line numbers, toggles the line's bookmark. */
function onEditorMouseDown(event) {
    if (event.target.type === monaco.editor.MouseTargetType.GUTTER_GLYPH_MARGIN && event.event.leftButton)
        toggleBookmark(event.target.position.lineNumber - 1);
}

UiDriver.registerEventHandler("C_CMD_TRIM_LEADING_SPACE", function(msg, data, prevReturn) {
    editLines(function(x) { return x.replace(/^\s+/, ""); });
});

UiDriver.registerEventHandler("C_CMD_ENABLE_MATH", function(msg, data, prevReturn) {
    // Monaco doesn't support LaTeX math rendering; no-op
});

UiDriver.registerEventHandler("C_FUN_IS_MATH_ENABLED", function(msg, data, prevReturn) {
    return false;
});

var tabToSpaceCounter = 0;
function tabToSpaceHelper(match, offset, tabSize) {
    var trueOffset = offset + tabToSpaceCounter;
    var numSpaces = tabSize - (trueOffset % tabSize);
    tabToSpaceCounter += numSpaces - 1;
    var space = "";
    for (var i = 0; i < numSpaces; i++) space += " ";
    return space;
}

UiDriver.registerEventHandler("C_CMD_TAB_TO_SPACE", function(msg, data, prevReturn) {
    editLines(function(x) {
        tabToSpaceCounter = 0;
        var tabSz = editor.getModel().getOptions().tabSize;
        return x.replace(/\t/g, function(match, offset) {
            return tabToSpaceHelper(match, offset, tabSz);
        });
    });
});

var spaceToTabCounter = 0;
function spaceToTabHelper(match, offset, tabSize) {
    var start = offset + spaceToTabCounter;
    var len = match.length;
    var result = "";
    var leading = tabSize - (start % tabSize);
    if (len >= leading) {
        result += "\t";
        len -= leading;
    }
    while (len >= tabSize) {
        result += "\t";
        len -= tabSize;
    }
    while (len > 0) {
        result += " ";
        len -= 1;
    }
    spaceToTabCounter -= (match.length - result.length);
    return result;
}

UiDriver.registerEventHandler("C_CMD_SPACE_TO_TAB_ALL", function(msg, data, prevReturn) {
    editLines(function(x) {
        spaceToTabCounter = 0;
        var tabSz = editor.getModel().getOptions().tabSize;
        return x.replace(/ +/g, function(match, offset) {
            return spaceToTabHelper(match, offset, tabSz);
        });
    });
});

UiDriver.registerEventHandler("C_CMD_SPACE_TO_TAB_LEADING", function(msg, data, prevReturn) {
    editLines(function(x) {
        spaceToTabCounter = 0;
        var tabSz = editor.getModel().getOptions().tabSize;
        return x.replace(/^ +/g, function(match, offset) {
            return spaceToTabHelper(match, offset, tabSz);
        });
    });
});

UiDriver.registerEventHandler("C_CMD_EOL_TO_SPACE", function(msg, data, prevReturn) {
    var text = editor.getModel().getValue();
    editor.getModel().setValue(text.replace(/\n/gm, " "));
});

UiDriver.registerEventHandler("C_CMD_GET_DOCUMENT_INFO", function(msg, data, prevReturn) {
    UiDriver.sendMessage("J_EVT_DOCUMENT_INFO", getDocumentInfo());
});

// ── Initialization ──

var _builtinThemes = ["vs", "vs-dark", "hc-black", "hc-light"];

$(document).ready(function () {
    // Apply any themes that were queued before monaco was fully loaded
    if (window.__pendingThemes) {
        for (var name in window.__pendingThemes) {
            if (window.__pendingThemes.hasOwnProperty(name)) {
                monaco.editor.defineTheme(name, window.__pendingThemes[name]);
            }
        }
        delete window.__pendingThemes;
    }

    var initialTheme = _defaultTheme === "default" ? "vs" : (_defaultTheme || "vs");

    editor = monaco.editor.create(document.querySelector(".editor"), {
        value: "",
        language: "plaintext",
        lineNumbers: "on",
        glyphMargin: true,
        renderLineHighlight: "all",
        matchBrackets: true,
        folding: true,
        minimap: { enabled: false },
        scrollBeyondLastLine: false,
        automaticLayout: true,
        theme: initialTheme,
        wordWrap: "off",
        fixedOverflowWidgets: true
    });

    monacoModel = editor.getModel();
    bookmarkDecorations = editor.createDecorationsCollection([]);
    spellDecorations = editor.createDecorationsCollection([]);
    editor.onDidScrollChange(scheduleSpellingRedraw);
    editor.onDidChangeModelContent(scheduleSpellingRedraw);
    editor.onDidChangeModelContent(onLinkedContentChange);
    editor.onMouseDown(onEditorMouseDown);

    cleanVersionId = 0;
    currentVersionId = 0;

    editor.onDidChangeModelContent(function() {
        currentVersionId++;
        onChange();
    });

    editor.onDidChangeCursorPosition(function() {
        onCursorActivity();
    });

    editor.onDidFocusEditorText(function() {
        UiDriver.sendMessage("J_EVT_GOT_FOCUS");
    });

    editor.focus();

    ScrollbarTheme.update(".monaco-editor");
    ThemeColors.report(".monaco-editor", readMonacoAccentColors);

    UiDriver.sendMessage("J_EVT_READY", null);
});
