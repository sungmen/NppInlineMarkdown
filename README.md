# NppInlineMarkdown

English | [한국어](README.ko.md)

A Notepad++ plugin that renders Markdown directly in the editor, without a separate preview pane.
It stays rendered while you edit: only the marks (`**`, `` ` `` and so on) of what the caret is in or next to appear, dimmed.
In a code block, both the first and the last ` ``` ` appear.
The document text is modified only by what you type and when you click a checkbox.

Rendering follows the standards: [CommonMark](https://spec.commonmark.org/) and
[GitHub Flavored Markdown](https://github.github.com/gfm/) (GFM). Syntax outside them is shown as written.

![NppInlineMarkdown in Notepad++](dist/screenshot.png)

## Roadmap

`[x]` done · `[-]` partly done · `[ ]` possible goal (neither the order nor whether to do it is decided)

### Implemented

**Text and links**

- [x] Bold, italic, inline code, `\*` escapes, with the emphasis rules of CommonMark
- [x] Links and images: the address is hidden and shown as a symbol
- [-] Images, also SVG, on lines that have only images; images between other text stay symbols. Web images only if turned on
- [x] Reference links `[text][label]`, `[label]`, with the definitions dimmed
- [x] Emphasis, code and links that span several lines of a paragraph
- [x] Addresses: `<https://...>`, `https://...`, `www....`, and email addresses such as `me@example.com`
- [x] Character references such as `&copy;` and `&#169;`, shown as their character
- [-] Math (LaTeX) drawn as formulas: `$$ ... $$` paragraphs and `math` code blocks, also in quotes and lists. In a sentence, `` $`...`$ `` stays as written
- [x] Footnotes `[^1]`, numbered as on GitHub; double-click a number to go to its text and back
- [-] Strikethrough: a line is drawn in tables and enlarged headings; body text is only dimmed
- [-] HTML tags and comments: dimmed, not hidden

**Blocks**

- [x] Heading levels 1 to 6: only the text size changes by default; color and background are optional
- [x] Underlined headings (`===`, `---`), also of several lines
- [x] Symbols for four bullet levels, numbered lists, task lists with checkboxes like GitHub's (`[ ]` `[x]`)
- [x] Quotes and nested quotes, horizontal rules, front matter
- [x] Quotes, headings and code blocks inside lists and quotes; indented code blocks
- [x] HTML blocks, in which Markdown is not interpreted, and comments that contain blank lines
- [x] Tables as in GFM: grid, fitted column widths, alignment, wrapping to the window width; also inside quotes and list items
- [x] Five kinds of callout, with the bar in the color of the kind
- [x] Mermaid diagrams (` ```mermaid `), drawn without an internet connection
- [-] Code blocks: only the background and language name are shown, without syntax highlighting

**Editing and settings**

- [x] Only what the caret touches is shown as source; headings, tables, formulas and images stay visible while edited
- [x] Click a checkbox to mark a task done or not done
- [x] Double-click a link to open its web page or file, or to go to a heading (`#name`)
- [x] The document text is modified only by clicking a checkbox, and turning rendering off restores Notepad++'s own look
- [x] Only documents whose Notepad++ language is Markdown are rendered, in both views
- [x] Folding by heading with Notepad++'s own fold margin and menu; folded headings are not remembered after a restart
- [x] Light and dark screens; a Custom window and `rendercustom.json` for symbols, colors and heading sizes
- [x] Automated tests matched one to one with the [behavior rules](docs/BEHAVIOR.md)

### Possible goals

**1. Can be added to the current structure**

- [ ] Keep the on/off state of the menu options after a restart
- [ ] Draw a real line through strikethrough in body text
- [ ] Default shortcuts for the menu commands

**2. Editing help** (changes the document only when the user asks for it)

- [ ] Tidy the column spacing of a table's source
- [ ] A window listing the headings (table of contents)

**3. Hard** (line height or external library problems must be solved first)

- [ ] Syntax highlighting inside code blocks
- [ ] Formulas and images drawn inside a sentence

**4. Distribution**

- [x] 32-bit (x86) build
- [-] ARM64 build, not tested yet
- [x] A build command that makes the release files (zip)
- [ ] Automated builds and tests (CI)
- [ ] Listing in Notepad++'s Plugins Admin

### Not goals (draft)

- A separate preview pane: showing the result directly in the editor is the purpose of this plugin.
- Changing the document text in order to render it
- Syntax outside CommonMark and GFM, such as `==highlight==`, `[-]` tasks and `[[wiki links]]`

## Features

- Headings, bold, italic, strikethrough (shown dimmed), inline code
- Links, reference links, images, Mermaid diagrams, LaTeX formulas, nested lists, task lists
- Block quotes and callouts such as `> [!NOTE]`
- Tables drawn as a grid with aligned columns
- Code blocks, horizontal rules, front matter
- Light and dark themes

A document is rendered only while both of these are on:

- its language in the Notepad++ **Language** menu is Markdown (any user-defined language whose name starts with "Markdown")
- **Plugins > Markdown Inline > Render Markdown inline**

Notepad++ includes "Markdown (preinstalled)" and selects it for `.md` and `.markdown` files.
For any other file, choose it in the **Language** menu.

## Headings

Headings get smaller level by level: 180, 160, 145, 130, 115 and 100% of the body text size for levels 1 to 6.
By default only the size and weight change. Colors and backgrounds for each level can be chosen in the settings (see Customize).
A background band is as tall as the text. A heading too tall for one line gets an annotation line below it, so body
line spacing does not change, the document is not modified, and the extra line has no line number. The band is centered
in those two lines, with the text centered in the band.
With the caret in it, a heading stays large and only its `#` marks appear. When several lines are selected, the headings among them are shown
as source at normal size and take one line; with the mouse this happens when the button is released, so lines do not move while dragging.
Double-clicking still selects the word that was first clicked, and triple-clicking its line.
A long heading is enlarged only as far as it fits the window, and a heading that wraps onto several lines keeps its
normal size.

## Tables

The row with the caret or a selection is shown as source, with its `|` and spaces, so it is edited like any other text. The other rows stay in the grid.
Up and Down stay in the column. With "Show source on caret line" off, the row with the caret stays in the grid too: Left and Right then move
from cell to cell, and Backspace and Delete never remove a `|` that is not visible.
Borders are not document lines, so they have no line numbers. Clicking a border moves the caret:

| Border | Caret moves to |
|---|---|
| Top | Header row |
| Below the header | Delimiter row (`\|---\|`) |
| Between body rows | The row below |
| Bottom | The line after the table |

Backspace at the start of the line after a table deletes the last row's closing `|` instead of joining the lines.
Tables follow the [GitHub Flavored Markdown spec](https://github.github.com/gfm/#tables-extension-), so they look the way GitHub shows them:

- The `|` at the start and end of a row may be left out.
- The header decides the number of columns. Missing cells are drawn empty, and extra cells are not shown.
- A table ends only at a blank line or where another block starts, such as a heading, list or quote. Text right below a
  table, even without any `|`, is its next row.
- `|` separates cells even inside inline code; write `\|` to keep it in the cell.
- A table can be inside a quote or a list item, whose marks stay visible to the left of the grid.

Tables longer than 2000 rows are left as source.

## Diagrams, formulas and images

A ` ```mermaid ` code block is shown as its diagram, a ` ```math ` code block or a paragraph between `$$` as its formula, and images on
a line that has only images are shown there. Click one to get its source.
A formula or image then stays visible right below its source, and the formula follows what you type. A diagram is shown again when the caret leaves.
They are made to fit the window, and take empty rows that are only on screen, without line numbers.

- **Diagrams** need Microsoft Edge WebView2, which is part of Windows 11. Without it, or if the diagram is not valid, the code is shown.
  [Mermaid](https://mermaid.js.org/) is in the DLL, and diagrams cannot load anything or run scripts.
  The hidden browser starts with the first diagram, formula or SVG image, uses about 70 to 140 MB, and ends when nothing has been drawn for a minute.
  Its files are in `NppInlineMarkdown\WebView2` in the folder that Notepad++ gives to plugins (`plugins\Config`).
- **Formulas** need WebView2 too. They are drawn by [MathJax](https://www.mathjax.org/), which is in the DLL and which GitHub uses too.
  They are drawn as written. GitHub changes some of the text between `$$` first, such as `\{` or `\\` within a line, so for GitHub a ` ```math ` code block is safer.
  Commands for links and HTML do not work, and `\newcommand` counts only in its own formula. A formula that is not valid stays as written.
- **Images** must be files with an address relative to a saved document: SVG, which also needs WebView2, or a format that Windows can read,
  such as PNG, JPEG, GIF (first picture only) and BMP. As on GitHub, several images in a paragraph are shown side by side.
- **Web images** are not loaded unless you turn on **Plugins > Markdown Inline > Load web images**, so opening a document contacts no server.
  When it is on, the servers of the images can see your IP address and when you opened the document. Only `https` addresses are loaded, without
  cookies, up to 10 MB each. It is off again after Notepad++ is restarted.

## Checkboxes and links

Clicking a checkbox changes `[ ]` to `[x]` or back, without moving the caret; Undo takes it back. While the caret is
next to a checkbox, it is shown as source and cannot be clicked.

Double-clicking a link or image opens its address. A single click only moves the caret.

| Address | What happens |
|---|---|
| `https://...`, `http://...`, `mailto:...` | Opens in the browser or mail program |
| `docs/a.md` (relative to the document) | Opens in Notepad++; a folder opens in Explorer, a picture or PDF in its own program |
| `#name`, `docs/a.md#name` | Goes to the heading that GitHub gives this name |
| A footnote number | Goes to the text of the footnote, or from there back to the first reference |
| Anything else, such as `file:`, `C:\...`, `/...` or `\\server\...` | Not opened, for safety; the status bar says so |

Programs are never run. To select a word in a link, click it once and use the keyboard, or drag.

## Folding

Click the button in the fold margin next to a heading, or use Notepad++'s **View** menu (**Fold All**, **Fold Level** and so on).
Folding a heading hides everything up to the next heading of the same or a higher level, so folding `#` also hides the `##`
and `###` below it. An underlined heading has its button on its first line.

Headings stay folded when you save or switch tabs, but not after Notepad++ is restarted.

## Install

1. Close Notepad++.
2. Take the zip that matches your Notepad++: `x64` for 64-bit, `x86` for 32-bit or `arm64` for ARM 64-bit. **? > About Notepad++** shows which one you have.
3. Copy `NppInlineMarkdown.dll` from it to `<Notepad++>\plugins\NppInlineMarkdown\NppInlineMarkdown.dll`.
4. Start Notepad++ and open a Markdown file.

Toggle these options in the **Plugins > Markdown Inline** menu:

- **Render Markdown inline**: when off, the plugin does nothing and the file looks as it does without the plugin,
  including Notepad++'s own highlighting for its language
- **Show source on caret line**: shows the marks of what the caret is in or next to (the text keeps its look)
- **Load web images**: see [Diagrams, formulas and images](#diagrams-formulas-and-images); off at each start

**Custom...** in the same menu opens a window for choosing symbols and colors.

Tested with 64-bit Notepad++ 8.9.8.1 and 32-bit Notepad++ 8.9.9.1. The ARM64 build has not been tested yet.

## Customize

**Plugins > Markdown Inline > Custom...** changes the symbol, text color and background of each element, and the text size of headings.
Every choice is saved at once to the `custom` section of `rendercustom.json` next to the DLL and shown in the editor.
Items with custom settings are marked with `*`.

The default symbols are plain ASCII so that they look right in any font. Checkboxes are drawn by the plugin (**Box** in the window).
The window offers ASCII symbols first, followed only by the Unicode symbols that the current editor font contains.
Any other single character can be typed in, but may be drawn in a different font or as an empty box.

- **Reset this item** removes the item from `custom`.
- **Edit in JSON** writes the item's current values to `custom` and opens the file at that line.

The window is in Korean when the Windows display language is Korean, and in English otherwise.

```json
{
  "custom": {
    "link": { "color": "blue", "glyph": "→" }
  }
}
```

`custom` takes precedence over `elements`. The window rewrites only the `custom` section.
The folder containing the DLL must be writable.

### Edit the file by hand

Shapes and colors come from [src/settings/rendercustom.json](src/settings/rendercustom.json), which is built into the DLL.
To change them, put a `rendercustom.json` next to `NppInlineMarkdown.dll` with only the keys you want to override:

```json
{
  "elements": {
    "bullet1": { "glyph": "▶", "color": "#FF8800" },
    "heading1": { "color": "red", "background": "red", "tint": 14 }
  }
}
```

- `color`, `background`: `#RRGGBB`, a name from `colors` (with `light` and `dark` values), or `fg`, `bg`, `dim`
- `tint`: how strongly `background` is mixed into the editor background (0–100, default 100)
- `scale`: heading text size in percent (100-200, default 100)
- `glyph`: the replacement shape, a single character; `fallback` is used when the document encoding cannot represent it.
  For `taskUnchecked` and `taskChecked`, `box` draws a checkbox (the default).

The file is read again when you switch tabs or save a file. Invalid JSON falls back to the defaults.

## Build

Requires CMake 3.20+ and Visual Studio with the C++ workload. The WebView2 SDK is downloaded the first time the build is configured.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

For 32-bit and ARM64 Notepad++, use a folder of their own. ARM64 needs the "MSVC Build Tools for ARM64/ARM64EC" of Visual Studio:

```powershell
cmake -S . -B build-x86 -A Win32
cmake --build build-x86 --config Release
cmake -S . -B build-arm64 -A ARM64
cmake --build build-arm64 --config Release
```

To make the files of a release, commit all changes and run this for each folder:

```powershell
cmake --build build --config Release --target release
cmake --build build-x86 --config Release --target release
cmake --build build-arm64 --config Release --target release
```

This puts four files in `dist`, which must be offered together:

- `NppInlineMarkdown-<version>-x64.zip`, `-x86.zip` and `-arm64.zip`: the DLL with `LICENSE`, `THIRD_PARTY_NOTICES.md` and the license of MathJax
- `NppInlineMarkdown-<version>-source.zip`: the source code of the same version, as the GPL requires

### Source layout

Each item has a header with its declarations and a `.cpp` with its implementation. The path is the namespace:
`src/markdown/heading.h` declares `markdown::heading`, and `src/view/view.h` declares `view`. To change headings, for
example, look at the files named `heading`.

| Unit | Syntax analysis `src/markdown` | Applying to the editor `src/view` | Drawing on top `src/overlay` |
|---|---|---|---|
| Common | `markdown` | `view` | `overlay`, `canvas` |
| Body text | `text`, `link`, `entity`, `paragraph`, `references` | `text` | `text` |
| Headings | `heading` | `space` | `heading` |
| Tables | `table` | - | `table` |
| Diagrams, formulas, images | `fence`, `paragraph`, `image` | `space` | `picture` |
| Checkboxes | `block` | `text` | `checkbox` |
| Folding | `heading` | `fold` | - |
| Horizontal rules | `block`, `marks` | `rule` | - |
| Caret and selection | - | `view` | `caret`, `selection` |

| File in `src` | Namespace | Role |
|---|---|---|
| `common/ascii.h` | `common::ascii` | Kinds of ASCII characters |
| `common/encoding` | `common::encoding` | Converts text between UTF-16 and the encoding of a document |
| `common/message_window` | `common::message_window` | Hidden window that receives messages from other threads |
| `editor/editor` | `editor` | Calls to one Scintilla editor |
| `editor/space` | `editor::space` | Empty rows below a line, made with annotations |
| `notepad/document` | `notepad::document` | Which document each view of Notepad++ shows, and its folder |
| `notepad/language` | `notepad::language` | Checks whether a document's language is Markdown, and restores Notepad++'s own highlighting when rendering is turned off |
| `markdown/markdown` | `markdown` | Styles, the state after each line, and what is known of the document |
| `markdown/block` | `markdown::block` | Line-level syntax: front matter, code blocks, quotes, callouts, horizontal rules, lists |
| `markdown/marks` | `markdown::marks` | Marks that start a list, footnote or horizontal rule |
| `markdown/heading` | `markdown::heading` | Heading lines, and the names links use for them |
| `markdown/table` | `markdown::table` | Cells and alignment of tables, and their source lines |
| `markdown/html` | `markdown::html` | Where HTML blocks and tags start and end, and their lines |
| `markdown/text` | `markdown::text` | Bold, italic, strikethrough, inline code, links, images, addresses |
| `markdown/link` | `markdown::link` | Parts of links: addresses, titles, labels, reference definitions |
| `markdown/entity` | `markdown::entity` | Character references; the names of HTML 5 are in `entities.inc` |
| `markdown/paragraph` | `markdown::paragraph` | Puts the lines of a paragraph together, and finds the link at a position and formulas |
| `markdown/references` | `markdown::references` | Collects the reference definitions and footnotes of the document |
| `markdown/fence` | `markdown::fence` | Finds a whole code block and its language |
| `markdown/image` | `markdown::image` | Finds lines that have only images |
| `view/view` | `view` | Caret and selection state, common options |
| `view/text` | `view::text` | Colors, font styles, symbol styles |
| `view/space` | `view::space` | Which lines need empty rows for enlarged headings, diagrams, formulas and images |
| `view/fold` | `view::fold` | Folding by heading |
| `view/rule` | `view::rule` | Horizontal rules |
| `overlay/overlay` | `overlay` | Transparent window, updates, mouse and key handling |
| `overlay/canvas` | `overlay::canvas` | What everything drawn shares: Direct2D, the bitmap, the measures of a line |
| `overlay/text` | `overlay::text` | Text layout and drawing, converting coordinates to source positions |
| `overlay/selection` | `overlay::selection` | Selected text, and the line with the caret |
| `overlay/caret` | `overlay::caret` | Caret in enlarged headings and tables, place of the input method window |
| `overlay/heading` | `overlay::heading` | Enlarged headings |
| `overlay/table` | `overlay::table` | Table grid, column widths, and the keys that move in a table |
| `overlay/checkbox` | `overlay::checkbox` | Checkboxes of task lists |
| `overlay/picture` | `overlay::picture` | Diagrams, formulas and images |
| `media/picture` | `media::picture` | Reads pictures, and keeps those of diagrams, formulas and images |
| `media/browser` | `media::browser` | Draws Mermaid diagrams, formulas and SVG images in the hidden browser, with the page `browser.html` |
| `media/image` | `media::image` | Reads images in another thread |
| `media/web` | `media::web` | Downloads web images |
| `settings/settings` | `settings` | Reads and writes the `rendercustom.json` file, whose defaults are built into the DLL |
| `settings/theme` | `settings::theme` | Color, symbol and size values, and JSON parsing |
| `settings/dialog` | `settings::dialog` | The Custom window |
| `settings/items` | `settings::items` | Items and symbol choices of the Custom window |
| `link/address` | `link::address` | Where the address of a link leads, and the names GitHub gives headings |
| `link/open` | `link::open` | Opens web addresses, files and headings |
| `plugin.cpp` | `plugin` | Connection to Notepad++: exported functions, menu, notifications |

`common`, `markdown`, `settings/theme`, `link/address` and `media/web` do not depend on Notepad++ or Scintilla, so `test/unit` tests them on
their own.

### Behavior rules and tests

The behavior the plugin must keep is numbered in [docs/BEHAVIOR.md](docs/BEHAVIOR.md), and every rule has a
[GoogleTest](https://github.com/google/googletest) test with the same number. A change in behavior also changes its
rule, in both the English and the Korean version, and its test.

```powershell
pwsh test/run_tests.ps1 -NppExe "C:/Program Files/Notepad++/notepad++.exe"
pwsh test/run_tests.ps1 -Arch x86 -NppExe "<folder of a 32-bit Notepad++>/notepad++.exe"
pwsh test/run_tests.ps1 -Arch arm64 -NppExe "<folder of an ARM64 Notepad++>/notepad++.exe"
```

On a PC that is not ARM64, `-Arch arm64` only builds.

| File | What it checks |
|---|---|
| `test/unit/markdown_*_test.cpp` | Syntax analysis, one file for each item (runs without Notepad++, like all of `test/unit`) |
| `test/unit/table_test.cpp`, `theme_test.cpp`, `link_test.cpp`, `web_test.cpp` | Table structure, settings, addresses, downloads |
| `test/unit/spec_test.cpp` | That rules and tests are fully matched, and that the English and Korean versions list the same rules |
| `test/unit/markdown_tools` | Tools shared by the syntax tests |
| `test/notepad/*_test.cpp` | Behavior in a real Notepad++ copied to a temporary folder, one file for each item |
| `test/notepad/notepad`, `real` | Tools for running and controlling Notepad++, and what the groups of tests share |
| `test/testMDFile` | Documents to look at in Notepad++, one for each feature; `sample.md` has a little of everything |

GoogleTest is downloaded the first time the build is configured and is not part of the plugin DLL. Use
`-DBUILD_TESTING=OFF` to leave the tests out.

## Acknowledgements

Inspired by [render-markdown.nvim](https://github.com/MeanderingProgrammer/render-markdown.nvim)
(MIT, Copyright (c) 2024 Vlad). This is an independent project and is not affiliated with or
endorsed by its author or the Notepad++ project.

## License

Copyright (C) 2026 sungmen (spe0678@gmail.com)

GPL-3.0-or-later. See [LICENSE](LICENSE).

### Libraries in use

| Library | Used for | Copyright | License | In the DLL |
|---|---|---|---|---|
| [Scintilla](https://www.scintilla.org/) | Interface to the editor (header files) | Copyright 1998-2021 Neil Hodgson | [Scintilla](THIRD_PARTY_NOTICES.md#scintilla) (HPND) | Yes |
| [Notepad++](https://github.com/notepad-plus-plus/notepad-plus-plus) | Interface to Notepad++ (header files) | Copyright (C) 2024 Don HO | GPL-3.0-or-later | Yes |
| [Mermaid](https://github.com/mermaid-js/mermaid) 13.0.0 | Drawing diagrams | Copyright (c) 2014 - 2026 Knut Sveidqvist | [MIT](third_party/mermaid/LICENSE) | Yes |
| [MathJax](https://github.com/mathjax/MathJax) 3.2.2 | Drawing formulas | Copyright (c) The MathJax Consortium | [Apache-2.0](third_party/mathjax/LICENSE) | Yes |
| [Microsoft Edge WebView2 SDK](https://www.nuget.org/packages/Microsoft.Web.WebView2) 1.0.4443.33 | Starting the browser that draws them | Copyright (C) Microsoft Corporation | [BSD-3-Clause](THIRD_PARTY_NOTICES.md#microsoft-edge-webview2-sdk) | Yes |
| [GoogleTest](https://github.com/google/googletest) 1.17.0 | Tests | Copyright 2008, Google Inc. | BSD-3-Clause | No, tests only |
| [CommonMark Spec](https://spec.commonmark.org/0.31.2/) 0.31.2 | Examples in a test | Copyright (C) 2014-16 John MacFarlane | [CC-BY-SA-4.0](THIRD_PARTY_NOTICES.md#commonmark-spec) | No, tests only |

The full license texts are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and the `LICENSE` files linked above.
The files of Mermaid and MathJax are unchanged and contain code from other projects:

- Mermaid
  - d3-sankey (BSD-3-Clause, Copyright 2015 Mike Bostock), d3-array (BSD-3-Clause, Copyright 2010-2020 Mike Bostock),
    d3-shape (BSD-3-Clause, Copyright 2010-2015 Mike Bostock), d3-hierarchy (ISC, Copyright 2010-2021 Mike Bostock),
    d3-format (ISC, Copyright 2010-2026 Mike Bostock)
  - venn.js (MIT, Copyright (c) 2013 Ben Frederickson, 2021 Samuel Gratzl), fmin (BSD-3-Clause, Copyright 2016 Ben Frederickson)
  - ZenUML Core (MIT, Copyright (c) 2022 Peng Xiao), @braintree/sanitize-url (MIT, Copyright (c) 2017 Braintree),
    mermaid-ascii (MIT, Copyright (c) 2023 Alexander Grooff)
- MathJax
  - mhchemParser (Apache-2.0, Copyright (c) 2015-2021 Martin Hensel)
  - Speech Rule Engine (Apache-2.0, Copyright 2014-21 Volker Sorge)
  - mj-context-menu (Apache-2.0, Copyright (c) 2015-2016 The MathJax Consortium)

The other parts of Windows that it uses, such as Direct2D, DirectWrite, WIC and WinHTTP, are not distributed with it.
