# Development

English | [한국어](DEVELOPMENT.ko.md)

How to build is in the [README](../README.md#build).

## Release files

To make the files of a release, commit all changes and run this for each folder:

```powershell
cmake --build build --config Release --target release
cmake --build build-x86 --config Release --target release
cmake --build build-arm64 --config Release --target release
```

This puts four files in `dist`, which must be offered together:

- `NppInlineMarkdown-<version>-x64.zip`, `-x86.zip` and `-arm64.zip`: the DLL with `LICENSE`, `THIRD_PARTY_NOTICES.md` and the license of MathJax
- `NppInlineMarkdown-<version>-source.zip`: the source code of the same version, as the GPL requires

## Source layout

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

## Behavior rules and tests

The behavior the plugin must keep is numbered in [BEHAVIOR.md](BEHAVIOR.md), and every rule has a
[GoogleTest](https://github.com/google/googletest) test with the same number. A change in behavior also changes its
rule, in both the English and the Korean version, and its test.

```powershell
pwsh test/run_tests.ps1 -NppExe "C:/Program Files/Notepad++/notepad++.exe"
pwsh test/run_tests.ps1 -Arch x86 -NppExe "<folder of a 32-bit Notepad++>/notepad++.exe"
pwsh test/run_tests.ps1 -Arch arm64 -NppExe "<folder of an ARM64 Notepad++>/notepad++.exe"
```

On a PC that is not ARM64, `-Arch arm64` only builds.

[GitHub Actions](../.github/workflows/build.yml) runs the same tests for x64, x86 and ARM64 on every pull request and every change of `main`.
When they pass, the page of the run offers the release files for 7 days.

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

## Settings file

Shapes and colors come from [src/settings/rendercustom.json](../src/settings/rendercustom.json), which is built into the DLL.
To change them, put a `rendercustom.json` in `%APPDATA%\Notepad++\plugins\Config\NppInlineMarkdown\`
(`plugins\Config\NppInlineMarkdown\` of a portable Notepad++) with only the keys you want to override:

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
The **Custom...** window saves its choices in the `custom` section, which takes precedence over `elements`.
