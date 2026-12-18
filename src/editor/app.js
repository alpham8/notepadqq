var editor;
var changeGeneration;
var forceDirty = false;

// The history generation of the document, which changes with every edit and every undo; the C++ side compares it to
// see whether a document changed since it was saved.
CodeMirror.defineExtension("getHistoryGeneration", function () {
    return this.getDoc().history.generation;
});

// Markdown is highlighted as GitHub Flavored Markdown (task lists, strikethrough, fenced code in its own language),
// with the formatting marks such as "#" and "**" tagged, so that they can be dimmed.
CodeMirror.defineMIME("text/x-markdown", { name: "gfm", highlightFormatting: true });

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
    clearBookmarks();
    editor.setValue(value);
});

UiDriver.registerEventHandler("C_FUN_GET_VALUE", function(msg, data, prevReturn) {
    return editor.getValue("\n");
});

/* Returns true if the editor is clean, false if
   it's dirty or it's clean but forceDirty = true.
   You'll generally want to use this function instead of
   CodeMirror.isClean()
*/
function isCleanOrForced(generation) {
    return !forceDirty && editor.isClean(generation);
}

UiDriver.registerEventHandler("C_CMD_MARK_CLEAN", function(msg, data, prevReturn) {
    forceDirty = false;
    changeGeneration = editor.changeGeneration(true);
    UiDriver.sendMessage("J_EVT_CLEAN_CHANGED", isCleanOrForced(changeGeneration));
});

UiDriver.registerEventHandler("C_CMD_MARK_DIRTY", function(msg, data, prevReturn) {
    forceDirty = true;
    UiDriver.sendMessage("J_EVT_CLEAN_CHANGED", isCleanOrForced(changeGeneration));
});

UiDriver.registerEventHandler("C_FUN_IS_CLEAN", function(msg, data, prevReturn) {
    return isCleanOrForced(changeGeneration);
});

UiDriver.registerEventHandler("C_FUN_GET_HISTORY_GENERATION", function(msg, data, prevReturn) {
    return editor.getHistoryGeneration();
});

UiDriver.registerEventHandler("C_CMD_SET_LANGUAGE", function(msg, data, prevReturn) {
    editor.setOption('mode', data);

    // If math rendering is enable, refresh the rendering
    require(['features/latex/latex'], function(math) {
        math.refresh(editor);
    });
});

UiDriver.registerEventHandler("C_CMD_SET_INDENTATION_MODE", function(msg, data, prevReturn) {
    editor.setOption("indentWithTabs", data.useTabs);
    if (data.size !== undefined && data.size > 0) {
        editor.setOption("indentUnit", data.size);
        editor.setOption("tabSize", data.size);
    }

    editor.refresh();
});

UiDriver.registerEventHandler("C_FUN_GET_INDENTATION_MODE", function(msg, data, prevReturn) {
    return { useTabs: editor.options.indentWithTabs, size: editor.options.indentUnit };
});

UiDriver.registerEventHandler("C_FUN_GET_SELECTIONS_TEXT", function(msg, data, prevReturn) {
    return editor.getSelections("\n");
});

/* Replace the current selection with the provided array of strings.
   If the length of the array doesn't match the number of the current selections,
   the array will be joined by a newline and every selection will be replaced with the
   content of the joined string.

   data: {
        text: array of strings
        select: string used to specify where to place the cursor after the
                selection has been replaced. Possible values are "before",
                "after", or "selected".
   }
*/
UiDriver.registerEventHandler("C_CMD_SET_SELECTIONS_TEXT", function(msg, data, prevReturn) {
    var dataSelections = data.text;
    var selectedLines = editor.getSelections("\n");

    var selectMode = undefined;
    if (data.select === "before") selectMode = "start";
    else if (data.select === "selected") selectMode = "around";

    if (dataSelections.length == selectedLines.length)
        editor.replaceSelections(dataSelections, selectMode);
    else
        editor.replaceSelection(dataSelections.join("\n"), selectMode);
});

/*
    Retrieves a list of all current selections.
    These will always be sorted, and never overlap (overlapping selections
    are merged). Each object in the array contains anchor and head properties
    referring to {line, ch} objects.
*/
UiDriver.registerEventHandler("C_FUN_GET_SELECTIONS", function(msg, data, prevReturn) {
    var out = [];
    var sels = editor.listSelections();
    for (var i = 0; i < sels.length; i++) {
        out[i] = { anchor: {
                     line: sels[i].anchor.line,
                     ch: sels[i].anchor.ch
                   },
                   head: {
                     line: sels[i].head.line,
                     ch: sels[i].head.ch
                   }
                 };
    }
    return out;
});

UiDriver.registerEventHandler("C_CMD_SET_SELECTION", function(msg, data, prevReturn) {
    editor.setSelection(
        {
          line: data[0],
          ch: data[1]
        },
        {
          line: data[2],
          ch: data[3]
        }
    );
});

UiDriver.registerEventHandler("C_FUN_GET_TEXT_LENGTH", function(msg, data, prevReturn) {
    return editor.getValue("\n").length;
});

UiDriver.registerEventHandler("C_FUN_GET_LINE_COUNT", function(msg, data, prevReturn) {
    return editor.lineCount();
});

UiDriver.registerEventHandler("C_FUN_GET_CURSOR", function(msg, data, prevReturn) {
    var cur = editor.getCursor();
    return [cur.line, cur.ch];
});

UiDriver.registerEventHandler("C_CMD_SET_CURSOR", function(msg, data, prevReturn) {
    var line = data[0];
    var ch = data[1];
    editor.setCursor(line, ch);
});

UiDriver.registerEventHandler("C_CMD_SET_RTL", function(msg, data, prevReturn) {
    editor.setOption("direction", "rtl");
});

UiDriver.registerEventHandler("C_CMD_SET_LTR", function(msg, data, prevReturn) {
    editor.setOption("direction", "ltr");
});

UiDriver.registerEventHandler("C_FUN_GET_SCROLL_POS", function(msg, data, prevReturn) {
    var scroll = editor.getScrollInfo();
    return [scroll.left, scroll.top];
});

UiDriver.registerEventHandler("C_CMD_SET_SCROLL_POS", function(msg, data, prevReturn) {
    var left = data[0];
    var top = data[1];
    editor.scrollTo(left, top);
});

UiDriver.registerEventHandler("C_CMD_SELECT_ALL", function(msg, data, prevReturn) {
    editor.execCommand("selectAll");
});

UiDriver.registerEventHandler("C_CMD_UNDO", function(msg, data, prevReturn) {
    editor.undo();
});

UiDriver.registerEventHandler("C_CMD_REDO", function(msg, data, prevReturn) {
    editor.redo();
});

UiDriver.registerEventHandler("C_CMD_CLEAR_HISTORY", function(msg, data, prevReturn) {
    editor.clearHistory();
});

UiDriver.registerEventHandler("C_CMD_SET_LINE_WRAP", function(msg, data, prevReturn) {
    editor.setOption("lineWrapping", data == true);
});

UiDriver.registerEventHandler("C_CMD_SHOW_END_OF_LINE", function(msg, data, prevReturn) {
    editor.setOption("showEOL", !!data);
    editor.refresh();
});

UiDriver.registerEventHandler("C_CMD_SHOW_WHITESPACE", function(msg, data, prevReturn) {
    editor.setOption("showWhitespace", !!data);
    editor.refresh();
});

// Marks the start of every indentation level in a line's leading whitespace: one tab, or indentUnit spaces.
// Neighbouring levels get different styles, because CodeMirror merges neighbouring tokens of the same style into one
// element, which would draw a single line for several levels. Overlays get no state, so the level comes from the column.
var indentGuidesOverlay = {
    token: function (stream) {
        if (stream.string.slice(0, stream.pos).trim() !== "") {
            stream.skipToEnd();
            return null;
        }
        var unit = editor.getOption("indentUnit");
        var level = Math.floor(stream.column() / unit);
        var spaces = 0;
        if (stream.peek() === "\t") {
            stream.next();
            spaces = unit;
        } else {
            while (spaces < unit && stream.peek() === " ") {
                stream.next();
                spaces++;
            }
        }
        if (spaces === 0) {
            stream.skipToEnd();
            return null;
        }
        if (spaces < unit) {
            return null;
        }
        return level % 2 === 0 ? "indent-guide indent-guide-even" : "indent-guide indent-guide-odd";
    }
};

UiDriver.registerEventHandler("C_CMD_SHOW_INDENT_GUIDES", function (msg, data, prevReturn) {
    editor.removeOverlay(indentGuidesOverlay);
    if (data) {
        editor.addOverlay(indentGuidesOverlay);
    }
    editor.refresh();
});

// The wrap symbol is drawn by CSS at the end of every visual line but the last; it needs the height of one line.
function updateWrapSymbolLineHeight() {
    editor.getWrapperElement().style.setProperty("--nqq-line-height", editor.defaultTextHeight() + "px");
}

UiDriver.registerEventHandler("C_CMD_SHOW_WRAP_SYMBOL", function (msg, data, prevReturn) {
    updateWrapSymbolLineHeight();
    editor.getWrapperElement().classList.toggle("nqq-wrap-symbol", !!data);
});

/* Keys of the application's shortcuts. Qt WebEngine gives text editing keys such as Ctrl+U and Ctrl+D to the page
   before the application sees them, so the page hands them back instead of running a command of its own. */
var forwardedShortcutsKeyMap = null;

UiDriver.registerEventHandler("C_CMD_SET_FORWARDED_SHORTCUTS", function(msg, data, prevReturn) {
    if (forwardedShortcutsKeyMap !== null)
        editor.removeKeyMap(forwardedShortcutsKeyMap);

    var keyMap = {};
    Object.keys(data).forEach(function(keyName) {
        var shortcut = data[keyName];
        keyMap[keyName] = function() {
            // A macro plays its keys step by step: the shortcut is the answer to C_FUN_PLAY_KEY instead.
            if (macroPlayback.active)
                macroPlayback.shortcut = shortcut;
            else
                UiDriver.sendMessage("J_EVT_SHORTCUT", shortcut);
        };
    });
    forwardedShortcutsKeyMap = CodeMirror.normalizeKeyMap(keyMap);
    editor.addKeyMap(forwardedShortcutsKeyMap);
});

UiDriver.registerEventHandler("C_CMD_SET_COLUMN_RULERS", function(msg, data, prevReturn) {
    editor.setOption("rulers", (data || []).map(function(column) { return {column: column}; }));
});

UiDriver.registerEventHandler("C_CMD_SET_TABS_VISIBLE", function(msg, data, prevReturn) {
    editor.setOption("showTab", !!data);
    editor.refresh();
});

/* Search with a specified regex. Automatically select the text when found.
   The return value indicates whether a match was found.
   The return value is the array returned by the regex match method, in case you
   want to extract matched groups.

   regexStr: contains the regex string
   regexModifiers: contains the regex modifiers (e.g. "ig")
   forward: true if you want to search forward, false if backwards
*/
/* The match the last search selected, with the groups it captured in its context, so that "Replace" can replace
   exactly that match even when it is empty. */
var lastMatch = null;

/* Where the last empty match was found or replaced. Searching on from there must not stop at the same place again. */
var emptyMatchAt = null;

function findWith(searchCursor, forward) {
    return forward ? searchCursor.findNext() : searchCursor.findPrevious();
}

function isRepeatedEmptyMatch(searchCursor) {
    return emptyMatchAt !== null
        && !editor.somethingSelected()
        && CodeMirror.cmpPos(editor.getCursor(), emptyMatchAt) == 0
        && CodeMirror.cmpPos(searchCursor.from(), searchCursor.to()) == 0
        && CodeMirror.cmpPos(searchCursor.from(), emptyMatchAt) == 0;
}

function Search(regexStr, regexModifiers, forward) {
    var startPos;

    // Avoid getting stuck finding always the same text
    if (forward)
        startPos = editor.getCursor("to");
    else
        startPos = editor.getCursor("from");

    // We get a new cursor every time, because the user could have moved within
    // the editor and we want to start searching from the new position.
    var searchRegex = new RegExp(regexStr, regexModifiers);
    var searchCursor = editor.getSearchCursor(searchRegex, startPos, false);

    var ret = findWith(searchCursor, forward);
    // The cursor skips an empty match it has just returned, so asking it again moves on.
    if (ret && isRepeatedEmptyMatch(searchCursor))
        ret = findWith(searchCursor, forward);

    var wrapped = false;
    if (!ret) {
        wrapped = true;
        // Maybe the end was reached. Try again from the start.
        if (forward) {
            searchCursor = editor.getSearchCursor(searchRegex, null, false);
        } else {
            var line = editor.lineCount() - 1;
            var ch = editor.getLine(line).length;
            searchCursor = editor.getSearchCursor(searchRegex, {line: line, ch: ch}, false);
        }

        ret = findWith(searchCursor, forward);
    }

    lastMatch = null;
    emptyMatchAt = null;
    if (ret) {
        if (forward)
             editor.setSelection(searchCursor.from(), searchCursor.to());
        else
             editor.setSelection(searchCursor.to(), searchCursor.from());

        lastMatch = {regexStr: regexStr, regexModifiers: regexModifiers, from: searchCursor.from(),
                     to: searchCursor.to(), groups: ret};
        if (CodeMirror.cmpPos(lastMatch.from, lastMatch.to) == 0)
            emptyMatchAt = lastMatch.from;
    }

    // For the status line of the search window.
    return {found: !!ret, wrapped: !!ret && wrapped};
}

/*
   data[0]: contains the regex string
   data[1]: contains the regex modifiers (e.g. "ig")
   data[2]: true if you want to search forward, false if backwards
*/
UiDriver.registerEventHandler("C_FUN_SEARCH", function(msg, data, prevReturn) {
    return Search(data[0], data[1], data[2]);
});

/*
   Determine whether the proposed replacement contains
   group reuse tokens i.e. \1, \2, etc.
   (Helper function for search/replace & replace all.)
 */
function hasGroupReuseTokens(replacement){
    var groupReuseRegex = /\\([1-9])/g;
    return (groupReuseRegex.exec(replacement) !== null);
}
/*
   Substitute group reuse tokens (i.e. \1, \2, etc.) with 
   the matched groups provided.
   (Helper function for search/replace & replace all.)
   groups: contains array of regexp matches, where the first 
   entry is the whole match and the rest are groups.
   
*/
function applyReusedGroups(replacement, groups){
    //If we got match subgroups, see if we need to alter the replacement
    for (var iReuseGroup = 1; iReuseGroup < groups.length; iReuseGroup ++){
        //takes care of non-consecutive group reuse tokens,
        //i.e. in "\1 \3" with no "\2", the "\3" is ignored 
        groupToReuse = groups[iReuseGroup];
        replacement = replacement.replace(new RegExp("\\\\"+iReuseGroup, "g"), groupToReuse);
    }
    var groupReuseRegex = /\\([1-9])/g;
    //take care of all non-matched group reuse tokens (replace with empty string)
    //this is the Notepad++ functionality
    replacement = replacement.replace(groupReuseRegex,"");
    return replacement;
}

/*
   Must match the definition of enum class SearchMode
   in src/ui/include/Search/searchhelpers.h
*/
SearchMode = {
    PlainText:1,
    SpecialChars:2,
    Regex:3
}

/* Replace the currently selected text, then search with a specified regex (calls C_FUN_SEARCH)

   The return value indicates whether a match was found.
   The return value is the array returned by the regex match method, in case you
   want to extract matched groups.

   data[0]: contains the regex string
   data[1]: contains the regex modifiers (e.g. "ig")
   data[2]: true if you want to search forward, false if backwards
   data[3]: string to use as replacement
*/
/* The match the last search selected, if it is still selected and was found with the same regex; null otherwise. */
function selectedMatch(regexStr, regexModifiers) {
    if (lastMatch === null || lastMatch.regexStr !== regexStr || lastMatch.regexModifiers !== regexModifiers)
        return null;
    if (CodeMirror.cmpPos(editor.getCursor("from"), lastMatch.from) != 0
        || CodeMirror.cmpPos(editor.getCursor("to"), lastMatch.to) != 0)
        return null;
    return lastMatch;
}

/* Replaces the selected match, and leaves the cursor where the search in that direction goes on: an empty match
   would otherwise be found again right next to its replacement. */
function replaceMatch(match, replacement, forward) {
    var isEmpty = CodeMirror.cmpPos(match.from, match.to) == 0;
    editor.replaceRange(replacement, match.from, match.to);
    var end = editor.posFromIndex(editor.indexFromPos(match.from) + replacement.length);
    var cursor = forward ? end : match.from;
    editor.setCursor(cursor);
    lastMatch = null;
    emptyMatchAt = isEmpty ? cursor : null;
}

UiDriver.registerEventHandler("C_FUN_REPLACE", function(msg, data, prevReturn) {
    var regexStr = data[0];
    var regexModifiers = data[1];
    var forward = data[2];
    var searchMode = Number(data[4]);
    var match = selectedMatch(regexStr, regexModifiers);
    if (match !== null) {
        var withGroups = searchMode == SearchMode.Regex && hasGroupReuseTokens(data[3]);
        replaceMatch(match, withGroups ? applyReusedGroups(data[3], match.groups) : data[3], forward);
    } else if (editor.somethingSelected()) {
        var replacement = data[3];
        // Replace
        if (searchMode == SearchMode.Regex && hasGroupReuseTokens(replacement)) {
            var searchRegex = new RegExp(regexStr, regexModifiers);
            groups = searchRegex.exec(editor.getSelection())
            if (groups !== null) { //groups === null should never occur!
                editor.replaceSelection(applyReusedGroups(replacement,groups));
            }
        } else {
            editor.replaceSelection(replacement);
        }
    }

    // Find next/prev
    return Search(regexStr, regexModifiers, forward);
});

/* The ranges to search: the selections with text in them if inSelection is set and there are any, else the whole
   document. */
function searchRanges(inSelection) {
    if (inSelection && editor.somethingSelected()) {
        return editor.listSelections()
            .filter(function(range) { return !range.empty(); })
            .map(function(range) { return {from: range.from(), to: range.to()}; });
    }
    var last = editor.lastLine();
    return [{from: CodeMirror.Pos(editor.firstLine(), 0), to: CodeMirror.Pos(last, editor.getLine(last).length)}];
}

/* Calls found(cursor, match) for each match of the regex inside the ranges. The last range comes first, so that
   replacing a match does not move the ranges before it; the end of a range moves with the replacements inside it. */
function forEachMatchInRanges(regex, ranges, found) {
    for (var i = ranges.length - 1; i >= 0; i--) {
        var end = editor.setBookmark(ranges[i].to);
        var cursor = editor.getSearchCursor(regex, ranges[i].from, false);
        var match;
        while ((match = cursor.findNext()) && CodeMirror.cmpPos(cursor.to(), end.find()) <= 0)
            found(cursor, match);
        end.clear();
    }
}

/*
   data[0]: regex, data[1]: modifiers, data[2]: replacement, data[3]: search mode,
   data[4]: true to replace in the selected text only
*/
UiDriver.registerEventHandler("C_FUN_REPLACE_ALL", function(msg, data, prevReturn) {
    var replacement = data[2];
    var hasReuseTokens = hasGroupReuseTokens(replacement) && Number(data[3]) == SearchMode.Regex;
    var count = 0;

    editor.operation(function() {
        forEachMatchInRanges(new RegExp(data[0], data[1]), searchRanges(!!data[4]), function(cursor, match) {
            count++;
            cursor.replace(hasReuseTokens ? applyReusedGroups(replacement, match) : replacement);
        });
    });
    return count;
});

/* data[0]: regex, data[1]: modifiers, data[2]: true to select the matches in the selected text only */
UiDriver.registerEventHandler("C_FUN_SEARCH_SELECT_ALL", function(msg, data, prevReturn) {
    var selections = [];
    forEachMatchInRanges(new RegExp(data[0], data[1]), searchRanges(!!data[2]), function(cursor) {
        selections.push({anchor: cursor.from(), head: cursor.to()});
    });

    if (selections.length > 0)
        editor.setSelections(selections);
    return selections.length;
});

/* data[0]: regex, data[1]: modifiers, data[2]: true to count the matches in the selected text only */
UiDriver.registerEventHandler("C_FUN_COUNT_MATCHES", function(msg, data, prevReturn) {
    var count = 0;
    forEachMatchInRanges(new RegExp(data[0], data[1]), searchRanges(!!data[2]), function() { count++; });
    return count;
});

UiDriver.registerEventHandler("C_FUN_GET_LANGUAGES", function(msg, data, prevReturn) {
    return Languages.languages;
});

/**
 * Selection and link colors of the current CodeMirror theme. CodeMirror only creates the elements that carry them
 * while text is selected or a link is visible, so they are read from hidden probes styled like the editor.
 */
function readCodeMirrorAccentColors(themedElement) {
    var probe = document.createElement("div");
    probe.className = themedElement.className + " CodeMirror-focused";
    probe.style.position = "absolute";
    probe.style.visibility = "hidden";

    var selection = document.createElement("div");
    selection.className = "CodeMirror-selected";
    var link = document.createElement("span");
    link.className = "cm-link";
    probe.appendChild(selection);
    probe.appendChild(link);
    document.body.appendChild(probe);

    var colors = {
        selection: window.getComputedStyle(selection).backgroundColor,
        link: window.getComputedStyle(link).color
    };
    probe.remove();

    return colors;
}

// Markdown classes and the theme classes whose colours they borrow when a theme does not style them itself.
var markdownColorSources = {
    "--nqq-md-header": "cm-keyword",
    "--nqq-md-strong": "cm-atom",
    "--nqq-md-em": "cm-variable-2",
    "--nqq-md-link": "cm-string",
    "--nqq-md-quote": "cm-comment",
    "--nqq-md-formatting": "cm-comment"
};

// Reads the colours of the active theme and hands them to the Markdown fallback rules in styles/app.css.
function updateMarkdownColors() {
    var wrapper = editor.getWrapperElement();
    var probe = document.createElement("div");
    probe.className = wrapper.className;
    probe.style.position = "absolute";
    probe.style.visibility = "hidden";
    var spans = {};
    for (var variable in markdownColorSources) {
        var span = document.createElement("span");
        span.className = markdownColorSources[variable];
        probe.appendChild(span);
        spans[variable] = span;
    }
    document.body.appendChild(probe);
    for (var name in spans) {
        wrapper.style.setProperty(name, window.getComputedStyle(spans[name]).color);
    }
    probe.remove();
}

UiDriver.registerEventHandler("C_CMD_SET_THEME", function(msg, data, prevReturn) {
    var link = undefined;
    if (data.path != "") {
        var stylesheet = $("link[href='" + data.path + "']");
        if (stylesheet.length > 0) {
            // Stylesheet already exists, move it to the bottom. Moving reloads it, so wait for it like for a new one.
            stylesheet.appendTo('head');
            link = stylesheet[0];
        } else {
            // Add the stylesheet
            link = addStylesheet(data.path);
        }
    }

    if (link === undefined) {
        editor.setOption("theme", data.name);
        ScrollbarTheme.update(".CodeMirror");
        ThemeColors.report(".CodeMirror", readCodeMirrorAccentColors);
        updateMarkdownColors();
    } else {
        link.onload = function () {
            editor.setOption("theme", data.name);
            ScrollbarTheme.update(".CodeMirror");
            ThemeColors.report(".CodeMirror", readCodeMirrorAccentColors);
            updateMarkdownColors();
        }
    }
});

UiDriver.registerEventHandler("C_CMD_SET_FONT", function (msg, data, prevReturn) {
    var fontSize = (data.size != "" && data.size > 0) ? ("font-size:" + (+data.size) + "px;") : "";
    // Escape backslashes, then every quote, so that any font name stays a single, valid CSS string.
    var escapedFamily = ('' + data.family).replace(/\\/g, "\\\\").replace(/'/g, "\\'");
    var fontFamily = data.family ? ("font-family:'" + escapedFamily + "';") : "";
    var lineHeight = (data.lineHeight != "" && data.lineHeight > 0) ? ("line-height:" + (+data.lineHeight) + "em;") : "";
    
    var styleTag = document.getElementById('userFont');

    if (styleTag) {
        styleTag.textContent = "div.editor > .CodeMirror { " + fontFamily + fontSize + lineHeight + " }";
    } else {
        styleTag = document.createElement("style");
        styleTag.id = 'userFont';
        styleTag.textContent = "div.editor > .CodeMirror { " + fontFamily + fontSize + lineHeight + " }";
        document.getElementsByTagName("head")[0].appendChild(styleTag);
    }

    // CodeMirror measures the gutter and the line heights once; measure again with the new font, and again once a
    // font that is still loading has arrived.
    editor.refresh();
    updateWrapSymbolLineHeight();
    document.fonts.ready.then(function () {
        editor.refresh();
        updateWrapSymbolLineHeight();
    });
});

UiDriver.registerEventHandler("C_CMD_SET_LINE_NUMBERS_VISIBLE", function (msg, data, prevReturn) {
    editor.setOption("lineNumbers", data);
    editor.refresh();
});

UiDriver.registerEventHandler("C_CMD_SET_OVERWRITE", function(msg, data, prevReturn) {
    editor.toggleOverwrite(data);
});

UiDriver.registerEventHandler("C_CMD_SET_SMART_INDENT", function(msg, data, prevReturn) {
    editor.options.smartIndent = data;
    return data;
});

UiDriver.registerEventHandler("C_CMD_SET_FOCUS", function(msg, data, prevReturn) {
    editor.focus();
});

UiDriver.registerEventHandler("C_CMD_BLUR", function(msg, data, prevReturn) {
    document.activeElement.blur();
});

UiDriver.registerEventHandler("C_FUN_DETECT_INDENTATION_MODE", function(msg, data, prevReturn) {
    var len = editor.lineCount();
    var regexIndented = /^([ ]{2,}|[\t]+)[^ \t]+?/g; // Is not blank, and is indented with tab or space

    for (var i = 0; i < len && i < 100; i++) {
        var line = editor.getLine(i);
        var matches = regexIndented.exec(line);
        if (matches !== null) {
            if (line[0] === "\t") { // Is a tab
                return {found: true, useTabs: true, size: 0};
            } else { // Is a space
                var size = matches[1].length;
                if (size === 2 || size === 4 || size === 8) {
                    return {found: true, useTabs: false, size: size};
                } else {
                    return {found: false};
                }
            }
        }
    }

    return {found: false};
});

UiDriver.registerEventHandler("C_CMD_DISPLAY_PRINT_STYLE", function(msg, data, prevReturn) {
    Printer.displayPrintStyle($(".editor")[0], editor);
});

UiDriver.registerEventHandler("C_CMD_DISPLAY_NORMAL_STYLE", function(msg, data, prevReturn) {
    Printer.displayNormalStyle($(".editor")[0], editor);
});

/*
    Get the word under the (first) cursor head, or an empty string if there isn't one.
*/
UiDriver.registerEventHandler("C_FUN_GET_CURRENT_WORD", function(msg, data, prevReturn) {
    var cur = editor.getCursor();
    var line = editor.getLine(cur.line);

    var strL = line.substring(0, cur.ch);
    var strR = line.substring(cur.ch);
    var regexL = /[^\w]?(\w*)$/;
    var regexR = /^(\w*)[^\w]?/;
    var matchL = regexL.exec(strL);
    var matchR = regexR.exec(strR);

    var word = "";
    if (matchL !== null) word += matchL[1];
    if (matchR !== null) word += matchR[1];

    return word;
});

UiDriver.registerEventHandler("C_CMD_DUPLICATE_LINE", function(msg, data, prevReturn) {
    duplicateCurrentLine(editor);
});

/* The lines a selection covers, first and last; a selection that ends at the start of a line leaves that line out. */
function linesOfSelection(range) {
    var from = range.from(), to = range.to();
    var last = to.ch === 0 && to.line > from.line ? to.line - 1 : to.line;
    return {first: from.line, last: last};
}

/* Moves all lines the selections cover one line up (direction -1) or down (+1); the selections move along. */
function moveSelectedLines(direction) {
    var ranges = editor.listSelections();
    var first = Infinity, last = -1;
    ranges.forEach(function(range) {
        var lines = linesOfSelection(range);
        first = Math.min(first, lines.first);
        last = Math.max(last, lines.last);
    });
    if ((direction < 0 && first === 0) || (direction > 0 && last === editor.lastLine()))
        return;

    var block = editor.getRange(CodeMirror.Pos(first, 0), CodeMirror.Pos(last, editor.getLine(last).length));
    editor.operation(function() {
        if (direction < 0) {
            var above = editor.getLine(first - 1);
            editor.replaceRange(block + "\n" + above, CodeMirror.Pos(first - 1, 0),
                                CodeMirror.Pos(last, editor.getLine(last).length), "+moveLine");
        } else {
            var below = editor.getLine(last + 1);
            editor.replaceRange(below + "\n" + block, CodeMirror.Pos(first, 0),
                                CodeMirror.Pos(last + 1, editor.getLine(last + 1).length), "+moveLine");
        }
        editor.setSelections(ranges.map(function(range) {
            return {anchor: CodeMirror.Pos(range.anchor.line + direction, range.anchor.ch),
                    head: CodeMirror.Pos(range.head.line + direction, range.head.ch)};
        }));
    });
}

UiDriver.registerEventHandler("C_CMD_MOVE_LINE_UP", function(msg, data, prevReturn) {
    moveSelectedLines(-1);
});

UiDriver.registerEventHandler("C_CMD_MOVE_LINE_DOWN", function(msg, data, prevReturn) {
    moveSelectedLines(1);
});

/* Joins the lines of each selection, or the cursor's line with the next one, as Notepad++ does: one space where
   lines meet, the white space around each line break removed, empty lines dropped. Bottom-up, so that earlier
   selections keep their positions. */
UiDriver.registerEventHandler("C_CMD_JOIN_LINES", function(msg, data, prevReturn) {
    var ranges = editor.listSelections().slice().sort(function(a, b) { return b.from().line - a.from().line; });
    editor.operation(function() {
        ranges.forEach(function(range) {
            var lines = linesOfSelection(range);
            var last = lines.last === lines.first ? lines.first + 1 : lines.last;
            if (last > editor.lastLine())
                return;
            var joined = editor.getLine(lines.first).replace(/\s+$/, "");
            for (var line = lines.first + 1; line <= last; line++) {
                var text = editor.getLine(line).trim();
                if (text !== "")
                    joined = joined.trim() === "" ? joined + text : joined + " " + text;
            }
            editor.replaceRange(joined, CodeMirror.Pos(lines.first, 0),
                                CodeMirror.Pos(last, editor.getLine(last).length), "+joinLines");
        });
    });
});

/* Scrolls the view by data lines (negative: up) and leaves the cursor where it is. */
UiDriver.registerEventHandler("C_CMD_SCROLL_LINES", function(msg, data, prevReturn) {
    editor.scrollTo(null, editor.getScrollInfo().top + data * editor.defaultTextHeight());
});

/* The column (block) selection, by visual column, as long as the selections are the ones it made: anchor and head
   are {line, column}, key describes the selections it set. */
var columnSelection = null;

function selectionsKey() {
    return editor.listSelections().map(function(range) {
        return range.anchor.line + ":" + range.anchor.ch + "-" + range.head.line + ":" + range.head.ch;
    }).join(";");
}

/* Position of a visual column on a line; a line too short for it gets its end. */
function chAtColumn(text, column) {
    return Math.min(text.length, CodeMirror.findColumn(text, column, editor.getOption("tabSize")));
}

/* Moves the head of the column selection by lines and columns, and selects the rectangle between it and the anchor
   on each line. A new column selection starts at the cursor. */
function extendColumnSelection(lineStep, columnStep) {
    if (columnSelection === null || columnSelection.key !== selectionsKey()) {
        var cursor = editor.getCursor("head");
        var column = CodeMirror.countColumn(editor.getLine(cursor.line), cursor.ch, editor.getOption("tabSize"));
        columnSelection = {anchor: {line: cursor.line, column: column}, head: {line: cursor.line, column: column}};
    }

    var anchor = columnSelection.anchor, head = columnSelection.head;
    head.line = Math.max(editor.firstLine(), Math.min(editor.lastLine(), head.line + lineStep));
    head.column = Math.max(0, head.column + columnStep);

    var ranges = [];
    var first = Math.min(anchor.line, head.line), last = Math.max(anchor.line, head.line);
    for (var line = first; line <= last; line++) {
        var text = editor.getLine(line);
        ranges.push({anchor: CodeMirror.Pos(line, chAtColumn(text, anchor.column)),
                     head: CodeMirror.Pos(line, chAtColumn(text, head.column))});
    }
    editor.setSelections(ranges, head.line === first ? 0 : ranges.length - 1);
    columnSelection.key = selectionsKey();
}

UiDriver.registerEventHandler("C_CMD_EXTEND_COLUMN_SELECTION_UP", function(msg, data, prevReturn) {
    extendColumnSelection(-1, 0);
});

UiDriver.registerEventHandler("C_CMD_EXTEND_COLUMN_SELECTION_DOWN", function(msg, data, prevReturn) {
    extendColumnSelection(1, 0);
});

UiDriver.registerEventHandler("C_CMD_EXTEND_COLUMN_SELECTION_LEFT", function(msg, data, prevReturn) {
    extendColumnSelection(0, -1);
});

UiDriver.registerEventHandler("C_CMD_EXTEND_COLUMN_SELECTION_RIGHT", function(msg, data, prevReturn) {
    extendColumnSelection(0, 1);
});

UiDriver.registerEventHandler("C_CMD_ADD_CURSOR_ABOVE", function(msg, data, prevReturn) {
    editor.execCommand("addCursorToPrevLine");
});

UiDriver.registerEventHandler("C_CMD_ADD_CURSOR_BELOW", function(msg, data, prevReturn) {
    editor.execCommand("addCursorToNextLine");
});

UiDriver.registerEventHandler("C_CMD_SPLIT_SELECTION_INTO_LINES", function(msg, data, prevReturn) {
    editor.execCommand("splitSelectionByLine");
});

UiDriver.registerEventHandler("C_CMD_SELECT_NEXT_OCCURRENCE", function(msg, data, prevReturn) {
    editor.execCommand("selectNextOccurrence");
});

UiDriver.registerEventHandler("C_CMD_SELECT_ALL_OCCURRENCES", function(msg, data, prevReturn) {
    editor.execCommand("findAllUnder");
});

UiDriver.registerEventHandler("C_CMD_TOGGLE_LINE_COMMENT", function(msg, data, prevReturn) {
    // Languages without line comments, such as HTML and CSS, get a block comment instead.
    editor.toggleComment({indent: true});
});

/* The selection, or the whole line of an empty one: a block comment of nothing would be of no use. */
function blockCommentRange(range) {
    if (!range.empty())
        return {from: range.from(), to: range.to()};
    var line = range.head.line;
    return {from: CodeMirror.Pos(line, 0), to: CodeMirror.Pos(line, editor.getLine(line).length)};
}

UiDriver.registerEventHandler("C_CMD_TOGGLE_BLOCK_COMMENT", function(msg, data, prevReturn) {
    editor.operation(function() {
        var ranges = editor.listSelections();
        for (var i = ranges.length - 1; i >= 0; i--) {
            var range = blockCommentRange(ranges[i]);
            // Whole lines get "/* … */" with spaces; part of a line gets the comment right around it.
            var fullLines = range.from.ch === 0 && range.to.ch === editor.getLine(range.to.line).length;
            if (!editor.uncomment(range.from, range.to))
                editor.blockComment(range.from, range.to, {fullLines: fullLines});
        }
    });
});

UiDriver.registerEventHandler("C_CMD_TRANSPOSE_LINE", function(msg, data, prevReturn) {

    var cur = editor.getCursor();

    if (cur.line > 0) {
        var line = editor.getLine(cur.line) + '\n' + editor.getLine(cur.line - 1);
        var from = { line: cur.line - 1, ch: 0          };
        var to   = { line: cur.line,     ch: line.length};

        editor.replaceRange(line, from, to);
        editor.setCursor(cur.line, cur.ch );
    }
    else {
        return false;
    }
});

UiDriver.registerEventHandler("C_CMD_DELETE_LINE", function(msg, data, prevReturn) {
    editor.execCommand("deleteLine");
    editor.changeGeneration(true);
});

UiDriver.registerEventHandler("C_CMD_TRIM_LEADING_TRAILING_SPACE", function(msg, data, prevReturn) {
    editLines(function (x) { return x.trim(); });
});

UiDriver.registerEventHandler("C_CMD_TRIM_TRAILING_SPACE", function(msg, data, prevReturn) {
    editLines(function (x) { return x.replace(/\s+$/, ""); });
});

/* Adds a line break at the end of the document unless it ends with one; for insert_final_newline. */
UiDriver.registerEventHandler("C_CMD_ENSURE_FINAL_NEWLINE", function(msg, data, prevReturn) {
    var last = editor.lastLine();
    var text = editor.getLine(last);
    if (text !== "")
        editor.replaceRange("\n", CodeMirror.Pos(last, text.length));
});

UiDriver.registerEventHandler("C_CMD_TRIM_LEADING_SPACE", function(msg, data, prevReturn) {
    editLines(function (x) { return x.replace(/^\s+/, ""); });
});

/* Bookmarks are markers in their own gutter. CodeMirror moves a gutter marker with its line and drops it with a
   deleted line, so the handles of the marked lines are the bookmarks. */
var BOOKMARK_GUTTER = "nqq-bookmarks";
var bookmarkHandles = [];

/* Whether a line, as editor.lineInfo() describes it, carries a bookmark; CodeMirror leaves gutterMarkers unset or
   null on lines without any marker. */
function hasBookmarkMarker(info) {
    return info !== null && Boolean(info.gutterMarkers && info.gutterMarkers[BOOKMARK_GUTTER]);
}

function isBookmarked(line) {
    return hasBookmarkMarker(editor.lineInfo(line));
}

function setBookmark(line, isOn) {
    var marker = null;
    if (isOn) {
        marker = document.createElement("div");
        marker.className = "nqq-bookmark";
    }
    var handle = editor.setGutterMarker(line, BOOKMARK_GUTTER, marker);
    if (isOn && bookmarkHandles.indexOf(handle) === -1)
        bookmarkHandles.push(handle);
}

/* The bookmarked lines in ascending order; forgets the handles of deleted or unmarked lines. */
function bookmarkedLines() {
    var lines = [];
    bookmarkHandles = bookmarkHandles.filter(function(handle) {
        var info = editor.lineInfo(handle);
        if (!hasBookmarkMarker(info))
            return false;
        lines.push(info.line);
        return true;
    });
    return lines.sort(function(a, b) { return a - b; });
}

/* Moves the cursor to the next bookmark after the cursor line, or the previous one before it, wrapping around. */
function jumpToBookmark(isForward) {
    var lines = bookmarkedLines();
    if (lines.length === 0)
        return;

    var current = editor.getCursor().line;
    var target = isForward ? lines[0] : lines[lines.length - 1];
    for (var i = 0; i < lines.length; i++) {
        var line = isForward ? lines[i] : lines[lines.length - 1 - i];
        if (isForward ? line > current : line < current) {
            target = line;
            break;
        }
    }
    editor.setCursor(target, 0);
    editor.scrollIntoView(null, editor.getScrollInfo().clientHeight / 3);
}

UiDriver.registerEventHandler("C_CMD_TOGGLE_BOOKMARK", function(msg, data, prevReturn) {
    var line = editor.getCursor().line;
    setBookmark(line, !isBookmarked(line));
});

UiDriver.registerEventHandler("C_CMD_NEXT_BOOKMARK", function(msg, data, prevReturn) {
    jumpToBookmark(true);
});

UiDriver.registerEventHandler("C_CMD_PREVIOUS_BOOKMARK", function(msg, data, prevReturn) {
    jumpToBookmark(false);
});

function clearBookmarks() {
    editor.clearGutter(BOOKMARK_GUTTER);
    bookmarkHandles = [];
}

UiDriver.registerEventHandler("C_CMD_CLEAR_BOOKMARKS", function(msg, data, prevReturn) {
    clearBookmarks();
});

/* Replaces the bookmarks with the given lines (0-based); lines past the end of the document are left out. */
UiDriver.registerEventHandler("C_CMD_SET_BOOKMARKS", function(msg, data, prevReturn) {
    editor.operation(function() {
        clearBookmarks();
        (data || []).forEach(function(line) {
            if (line >= 0 && line <= editor.lastLine())
                setBookmark(line, true);
        });
    });
});

UiDriver.registerEventHandler("C_FUN_GET_BOOKMARKS", function(msg, data, prevReturn) {
    return bookmarkedLines();
});

/* The position after a whole line: the start of the next line, or the end of the last one. */
function endOfWholeLine(line) {
    if (line < editor.lastLine())
        return CodeMirror.Pos(line + 1, 0);
    return CodeMirror.Pos(line, editor.getLine(line).length);
}

/* Selects the whole lines from anchorLine to headLine, in either direction. */
function selectWholeLines(anchorLine, headLine) {
    if (headLine >= anchorLine)
        editor.setSelection(CodeMirror.Pos(anchorLine, 0), endOfWholeLine(headLine));
    else
        editor.setSelection(endOfWholeLine(anchorLine), CodeMirror.Pos(headLine, 0));
}

/* The line a selection of whole lines started from, so that Shift+click on a line number extends it. */
function wholeLineAnchor() {
    var anchor = editor.getCursor("anchor");
    var head = editor.getCursor("head");
    if (anchor.ch === 0 && CodeMirror.cmpPos(anchor, head) > 0)
        return anchor.line - 1;
    return anchor.line;
}

/* A click on a line number selects the line, Shift extends the selection to it, and dragging selects more lines. */
function selectLinesFromGutter(line, event) {
    var anchorLine = event.shiftKey ? wholeLineAnchor() : line;
    selectWholeLines(anchorLine, line);
    editor.focus();

    function onMove(moveEvent) {
        selectWholeLines(anchorLine, editor.lineAtHeight(moveEvent.clientY, "window"));
    }
    function onUp() {
        document.removeEventListener("mousemove", onMove);
        document.removeEventListener("mouseup", onUp);
    }
    document.addEventListener("mousemove", onMove);
    document.addEventListener("mouseup", onUp);
}

function onGutterClick(cm, line, gutter, event) {
    if (event.button !== 0)
        return;
    if (gutter === BOOKMARK_GUTTER)
        setBookmark(line, !isBookmarked(line));
    else if (gutter === "CodeMirror-linenumbers")
        selectLinesFromGutter(line, event);
}

/* Spell checking. The overlay looks at the words of the lines CodeMirror draws: a word the C++ side reported as
   misspelled is underlined, a word not asked about yet is queued and sent in one message shortly after. The answer
   (C_CMD_SET_SPELLING_RESULTS) redraws the overlay. Words with digits or underscores, single letters, and words with
   capitals after the first letter (camelCase, HTTP) are left alone, so that code stays mostly clean. */
var SPELL_WORD = /[\p{L}\p{M}\p{N}_]+(?:['’][\p{L}\p{M}\p{N}_]+)*/u;
var SPELL_REQUEST_DELAY_MS = 100;
var SPELL_REQUEST_MAX_WORDS = 1000;
var spellCheck = {enabled: false, language: "", known: Object.create(null), queue: [], timer: null};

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

/* The overlay style of a word: "spell-error" if it is known to be misspelled. A word met for the first time is
   queued; null in known marks it as asked, so that it is sent only once. */
function spellingStyle(word) {
    if (!isWordToCheck(word))
        return null;

    var known = spellCheck.known[word];
    if (known === undefined) {
        spellCheck.known[word] = null;
        spellCheck.queue.push(word);
        if (spellCheck.timer === null)
            spellCheck.timer = setTimeout(sendQueuedWords, SPELL_REQUEST_DELAY_MS);
    }
    return known === false ? "spell-error" : null;
}

var spellOverlay = {
    name: "spellcheck",
    token: function(stream) {
        var match = stream.match(SPELL_WORD);
        if (match)
            return spellingStyle(match[0]);
        stream.next();
        stream.eatWhile(/[^\p{L}\p{M}\p{N}_]/u);
        return null;
    }
};

function redrawSpelling() {
    editor.removeOverlay(spellOverlay);
    if (spellCheck.enabled)
        editor.addOverlay(spellOverlay);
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

    var pos = editor.coordsChar({left: data[0], top: data[1]}, "window");
    var text = editor.getLine(pos.line);
    var words = new RegExp(SPELL_WORD.source, "gu");
    var match;
    while ((match = words.exec(text)) !== null) {
        var start = match.index;
        var end = start + match[0].length;
        if (pos.ch >= start && pos.ch <= end && spellCheck.known[match[0]] === false)
            return {word: match[0], from: [pos.line, start], to: [pos.line, end]};
        if (start > pos.ch)
            break;
    }
    return {};
});

/* Linked views ("Clone to Other View"): while linked, the page reports its edits, and applies the edits of the other
   view without reporting them back. Each change has the positions of the document as it was when it was made, so
   applying them in order reproduces the edit. */
var linkedView = {reportsChanges: false, applying: false};

function onChanges(cm, changes) {
    if (!linkedView.reportsChanges || linkedView.applying)
        return;
    UiDriver.sendMessage("J_EVT_CHANGES", changes.map(function(change) {
        return {from: [change.from.line, change.from.ch], to: [change.to.line, change.to.ch], text: change.text};
    }));
}

UiDriver.registerEventHandler("C_CMD_SET_CHANGE_REPORTING", function(msg, data, prevReturn) {
    linkedView.reportsChanges = Boolean(data);
});

/* Starts reporting edits and returns the text, in one step, so that every edit is either in the text or reported. */
UiDriver.registerEventHandler("C_FUN_START_CHANGE_REPORTING", function(msg, data, prevReturn) {
    linkedView.reportsChanges = true;
    return editor.getValue("\n");
});

UiDriver.registerEventHandler("C_CMD_APPLY_CHANGES", function(msg, data, prevReturn) {
    linkedView.applying = true;
    try {
        editor.operation(function() {
            data.forEach(function(change) {
                editor.replaceRange(change.text, CodeMirror.Pos(change.from[0], change.from[1]),
                                    CodeMirror.Pos(change.to[0], change.to[1]), "clone");
            });
        });
    } finally {
        linkedView.applying = false;
    }
});

/* Macro playback: types text or presses a key as the user did when recording. A key the page hands back as an
   application shortcut is returned instead of sent, so that C++ triggers its action before the next step. */
var macroPlayback = {active: false, shortcut: ""};

function typeMacroText(text) {
    if (text.length === 1) {
        // Character key bindings, such as the brackets around a selection, come first, as they do when typing.
        var handled = false;
        editor.triggerOnKeyPress({type: "keypress", charCode: text.charCodeAt(0), keyCode: text.charCodeAt(0),
                                  preventDefault: function() { handled = true; }, stopPropagation: function() {}});
        if (handled)
            return;
    }
    editor.operation(function() {
        if (editor.state.overwrite && !editor.somethingSelected()) {
            editor.setSelections(editor.listSelections().map(function(range) {
                var end = Math.min(range.head.ch + text.length, editor.getLine(range.head.line).length);
                return {anchor: range.head, head: CodeMirror.Pos(range.head.line, end)};
            }));
        }
        editor.replaceSelection(text, "end", "+input");
    });
}

/* data is {text} or {keyCode, key, code, ctrl, shift, alt, meta}; returns the shortcut of an action to trigger, or
   an empty string. */
UiDriver.registerEventHandler("C_FUN_PLAY_KEY", function(msg, data, prevReturn) {
    if (data.text !== undefined) {
        typeMacroText(data.text);
        return "";
    }

    macroPlayback.active = true;
    macroPlayback.shortcut = "";
    try {
        editor.triggerOnKeyDown({type: "keydown", keyCode: data.keyCode, key: data.key, code: data.code,
                                 ctrlKey: data.ctrl, shiftKey: data.shift, altKey: data.alt, metaKey: data.meta,
                                 preventDefault: function() {}, stopPropagation: function() {}});
    } finally {
        macroPlayback.active = false;
    }
    return macroPlayback.shortcut;
});

/* Replaces a range of the document; data is [fromLine, fromCh, toLine, toCh, text]. */
UiDriver.registerEventHandler("C_CMD_REPLACE_RANGE", function(msg, data, prevReturn) {
    editor.replaceRange(data[4], CodeMirror.Pos(data[0], data[1]), CodeMirror.Pos(data[2], data[3]));
});

UiDriver.registerEventHandler("C_CMD_ENABLE_MATH", function(msg, data, prevReturn) {
    require(['features/latex/latex'], function(math) {
        if (data) {
            math.enable(editor);
        } else {
            math.disable(editor);
        }
    });
})

UiDriver.registerEventHandler("C_FUN_IS_MATH_ENABLED", function(msg, data, prevReturn) {
    if (!require.defined('features/latex/latex')) {
        return false
    }

    var math = require('features/latex/latex');
    return math.isEnabled();
})

var tabToSpaceCounter = 0;
function tabToSpaceHelper(match, offset, tabSize) {
    /*
        string.replace() does not update the string inbetween invocations of this update function.
        Since we replace a single tab with multiple spaces we've got to keep track of the extra
        string length outselves. tabToSpaceCounter holds the number of extra spaces we've added.
     */
    var trueOffset = offset + tabToSpaceCounter
    
    var numSpaces = tabSize - (trueOffset % tabSize)
    
    // Since the original tab is replaced by a space we only need numSpaces-1 new spaces
    tabToSpaceCounter += numSpaces-1;

    // Generate the whitespace. Sadly " ".repeat(numSpaces) does not work with this js interpreter.
    var space = "";
    for (var i = 0; i< numSpaces; i++)
        space += " ";

    return space;
}

UiDriver.registerEventHandler("C_CMD_TAB_TO_SPACE", function(msg, data, prevReturn) {
    editLines(function (x) {
        tabToSpaceCounter = 0
        var tabSz = editor.getOption("tabSize")

        return x.replace(/\t/g, function(match, offset) {
            return tabToSpaceHelper(match, offset, tabSz)
        });

    });
});

var spaceToTabCounter = 0;
function spaceToTabHelper(match, offset, tabSize) {  
    // Like with tabToSpace, we need to keep track of the inserted/deleted character count.
    var start = offset + spaceToTabCounter
    var len = match.length
    var result = ""

    // Search for the first tab line manually
    var leading = tabSize - (start % tabSize)
    if (len >= leading) {
        result += "\t"
        len -= leading
    }
    
    // then replace spaces with tabs
    while(len>=tabSize) {
        result += "\t"
        len -= tabSize
    }
    
    // finally add spaces if we can't add tabs anymore
    while(len>0) {
        result += " "
        len -= 1
    }
    
    spaceToTabCounter -= (match.length - result.length)
    
    return result
}

UiDriver.registerEventHandler("C_CMD_SPACE_TO_TAB_ALL", function(msg, data, prevReturn) {
    editLines(function (x) {
        spaceToTabCounter = 0
        var tabSz = editor.getOption("tabSize")

        return x.replace(/ +/g, function(match, offset) {
            return spaceToTabHelper(match, offset, tabSz)
        });

    });
});

UiDriver.registerEventHandler("C_CMD_SPACE_TO_TAB_LEADING", function(msg, data, prevReturn) {
    editLines(function (x) {
        spaceToTabCounter = 0
        var tabSz = editor.getOption("tabSize")

        return x.replace(/^ +/g, function(match, offset) {
            return spaceToTabHelper(match, offset, tabSz)
        });

    });
});

function editLines(funct){
    editor.operation(function(){
        var len = editor.lineCount();
        for (var i = 0; i < len; i++) {
            var line = editor.getLine(i);
            var changed = funct(line);
            // Lines that stay the same are left alone, so that an edit of nothing is no change.
            if (changed !== line)
                editor.replaceRange(changed, {line: i, ch: 0}, {line: i, ch: line.length});
        }
    });
}

UiDriver.registerEventHandler("C_CMD_EOL_TO_SPACE", function(msg, data, prevReturn) {
    var text = editor.getValue("\n");
    editor.setValue(text.replace(/\n/gm," "));
});

function getDocumentInfo()
{
    var map = new Object();
    var selections = editor.getSelection("\n");
    var cursor = editor.getCursor("head");
    map["cursor"] = [cursor.line, cursor.ch];
    map["selections"] = [selections.split(/\r\n|\r|\n/).length, selections.length];
    map["content"] = [editor.lineCount(), editor.getValue().length];
    return map;
}

/**
* @brief Replies to the request for document information. 
*/
UiDriver.registerEventHandler("C_CMD_GET_DOCUMENT_INFO", function(msg, data, prevReturn) {
    UiDriver.sendMessage("J_EVT_DOCUMENT_INFO", getDocumentInfo());
});

function onCursorActivity(editor) {
    require(['libs/throttle-debounce/index'], function(thdb) {
        if (!onCursorActivity._throttled) {
            onCursorActivity._throttled = thdb.throttle(50, () => {
                UiDriver.sendMessage("J_EVT_CURSOR_ACTIVITY", getDocumentInfo());
            });
        }
        onCursorActivity._throttled();
    });
}

function onChange(editor, changeObj) {
    require(['libs/throttle-debounce/index'], function(thdb) {
        if (!onChange._throttled) {
            onChange._throttled = thdb.throttle(50, () => {
                UiDriver.sendMessage("J_EVT_CONTENT_CHANGED");
                UiDriver.sendMessage("J_EVT_CLEAN_CHANGED", isCleanOrForced(changeGeneration));
            });
        }
        onChange._throttled();
    });
}

/* Length in characters from which a selection counts as long; see keepLongSelectionsOutOfInput(). */
var LONG_SELECTION = 256 * 1024;

function isLongSelection(cm) {
    return cm.getSelection().length >= LONG_SELECTION;
}

/* CodeMirror copies the selected text into its hidden input on every change of the selection, where the browser takes
   it from when copying. For many megabytes that blocks the page for seconds and takes gigabytes (#144). A long
   selection is therefore represented by one character, which typing replaces as well, and copying and cutting hand
   over the text themselves. */
function keepLongSelectionsOutOfInput(cm) {
    var input = cm.display.input;
    var reset = input.reset;

    input.reset = function(typing) {
        if (this.contextMenuPending || (this.composing && typing) || !isLongSelection(cm)) {
            reset.call(this, typing);
            return;
        }
        this.prevInput = "";
        this.textarea.value = "-";
        if (cm.state.focused)
            this.textarea.select();
    };

    function copyLongSelection(cm, event) {
        if (!isLongSelection(cm))
            return;
        event.preventDefault();
        event.clipboardData.setData("text/plain", cm.getSelection());
        if (event.type === "cut")
            cm.replaceSelection("", null, "cut");
    }
    cm.on("copy", copyLongSelection);
    cm.on("cut", copyLongSelection);
}

/* Key handler that wraps the selected text in a pair of characters and keeps the text selected. Without a selection
   the key types as usual: closing brackets are not added while typing. */
function surroundSelections(open, close) {
    return function(cm) {
        if (!cm.somethingSelected())
            return CodeMirror.Pass;

        cm.operation(function() {
            var wrapped = cm.getSelections().map(function(text) { return open + text + close; });
            cm.replaceSelections(wrapped, "around");
            cm.setSelections(cm.listSelections().map(function(range) {
                var from = range.from(), to = range.to();
                return {anchor: CodeMirror.Pos(from.line, from.ch + open.length),
                        head: CodeMirror.Pos(to.line, to.ch - close.length)};
            }));
        });
    };
}

function duplicateCurrentLine(cm) {
    var cur = cm.getCursor();
    var line = cm.getLine(cur.line);
    var pos = {line: cur.line, ch: line.length};
    cm.replaceRange('\n' + line, pos);
}

$(document).ready(function () {
    editor = CodeMirror($(".editor")[0], {
        lineNumbers: true,
        mode: { name: "" },
        highlightSelectionMatches: {style: "selectedHighlight", wordsOnly: true, delay: 25},
        styleSelectedText: true,
        styleActiveLine: true,
        foldGutter: true,
        gutters: [BOOKMARK_GUTTER, "CodeMirror-linenumbers", "CodeMirror-foldgutter"],
        indentWithTabs: true,
        indentUnit: 4,
        tabSize: 4,
        matchBrackets: true,
        matchTags: {bothTags: true},
        extraKeys: {"Ctrl-Space": "autocomplete"},
        theme: _defaultTheme
    });

    editor.addKeyMap({
        "Tab": function (cm) {
            if (cm.somethingSelected()) {
                var sel = editor.getSelection("\n");
                // Indent only if there are multiple lines selected, or if the selection spans a full line
                if (sel.length > 0 && (sel.indexOf("\n") > -1 || sel.length === cm.getLine(cm.getCursor().line).length)) {
                    cm.indentSelection("add");
                    return;
                }
            }

            if (cm.options.indentWithTabs)
                cm.execCommand("insertTab");
            else
                cm.execCommand("insertSoftTab");
        },
        "Shift-Tab": function (cm) {
            cm.indentSelection("subtract");
        },
        // CodeMirror's own commands on keys of Notepadqq's default shortcuts. While an action has the key, the page
        // hands it back; once the key is free, it does nothing rather than something unexpected.
        "Ctrl-D": function() {},
        "Ctrl-U": function() {},
        "Shift-Ctrl-U": function() {},
        "Ctrl-Y": function() {}
    });

    editor.addKeyMap({
        "'('": surroundSelections("(", ")"),
        "'['": surroundSelections("[", "]"),
        "'{'": surroundSelections("{", "}"),
        "'\"'": surroundSelections("\"", "\""),
        "'''": surroundSelections("'", "'"),
        "'`'": surroundSelections("`", "`")
    });

    keepLongSelectionsOutOfInput(editor);

    changeGeneration = editor.changeGeneration(true);

    editor.on("change", onChange);
    editor.on("cursorActivity", onCursorActivity);
    editor.on("gutterClick", onGutterClick);
    editor.on("changes", onChanges);

    editor.on("focus", function() {
        UiDriver.sendMessage("J_EVT_GOT_FOCUS");
    });

    editor.focus();

    ScrollbarTheme.update(".CodeMirror");
    ThemeColors.report(".CodeMirror", readCodeMirrorAccentColors);

    UiDriver.sendMessage("J_EVT_READY", null);
});
