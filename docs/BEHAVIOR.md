# Behavior rules

English | [한국어](BEHAVIOR.ko.md)

This document numbers the behavior the plugin must keep. **Every rule has a test with the same number.**
For example, `H-06` is checked by the tests whose names start with `H06_`. If a rule has no test, or a test has no rule,
the `spec` test fails. It also fails if the English and Korean versions do not list the same rules.

- **Unit**: calls the code on its own. Notepad++ is not needed.
- **Real**: copies Notepad++ to a temporary folder, runs it and checks it. The installed Notepad++ is not touched.

## Headings (H)

| No. | Rule | Check |
|---|---|---|
| H-01 | A line with 1 to 6 `#`, a space and content is a heading. The `#` marks and the spaces after them are hidden, and by default no symbol is shown in their place. A symbol chosen in the settings is followed by a space. A closing run of `#` is hidden too. Seven `#`, `#tag` without a space, a heading without content and a heading inside a quote or list are not enlarged. | Unit, Real |
| H-02 | The text gets smaller from `#` to `######`, and the last level is the same size as the body (100%). Sizes are limited to 100–200%. | Unit |
| H-03 | A large heading that does not fit in one line takes two lines. The extra line exists only on screen, not in the document. | Real |
| H-04 | A heading that fits in one line takes only one line. A lower level never takes more lines than a higher level. | Real |
| H-05 | The background band of a heading that takes two lines is vertically centered in those two lines. | Real |
| H-06 | A heading stays large and keeps its rows while the caret is in it. Its `#` marks appear, and inside it the marks of what the caret touches (T-04), all with the size and color of the heading. | Real |
| H-07 | The lines below a heading do not move when the caret enters or leaves it. If its second row would be below the window, the view scrolls to show the whole heading. | Real |
| H-08 | Clicking a heading with the mouse does not move any lines either. | Real |
| H-09 | A change in the number of lines a heading takes does not push the caret off screen. | Real |
| H-10 | Clicking either the upper or the lower part of an enlarged heading moves the caret to that heading. | Real |
| H-11 | Enlarged headings do not change the line height of the body. | Real |
| H-12 | Double-clicking a heading selects a word and triple-clicking selects the line. The place first clicked counts, even if marks appear after the first click and the text shifts. | Real |
| H-13 | By default a heading differs from the body only in size and weight. Colors and backgrounds appear only when chosen in the settings. | Unit |
| H-14 | A paragraph with `===` or `---` below it is a level 1 or 2 heading, including all of its lines. | Unit, Real |
| H-15 | When several lines are selected, or there are several carets, the headings among them are shown as source and take one line, without the empty row below them, even off screen. When selecting with the mouse, this happens as soon as the button is released. When they are no longer selected, they take two lines again. | Real |
| H-16 | The caret and selected text in an enlarged heading are drawn at the size of its text, and typed text appears there. Shift with a click extends the selection to the character clicked. | Real |
| H-17 | While the caret is anywhere in the text of an underlined heading, its `===` or `---` is shown too, dimmed. It is hidden again when the caret leaves the heading. No lines move. | Unit, Real |

## Folding (F)

Neither CommonMark nor GFM defines folding. What a heading is follows them; the rest follows Notepad++.

| No. | Rule | Check |
|---|---|---|
| F-01 | A heading can be folded. Folding hides everything up to the line before the next heading of the same or a higher level, so folding `#` also hides every `##` and `###` below it. | Unit, Real |
| F-02 | Folding uses Notepad++'s own margin, with the button shape chosen there, and its own menu commands. "Fold Level 1" folds level 1 headings, and so on. | Real |
| F-03 | An underlined heading has its button on its first line. Its other lines and the underline are hidden with the content. | Unit, Real |
| F-04 | A `#` inside a code block or front matter and a heading inside a quote or list cannot be folded. A heading without content, such as `##` alone, still ends the section above it. A heading with no line below it to hide has no button. | Unit, Real |
| F-05 | When a heading is added, removed or changed to another level, the buttons and sections follow. Lines are never left hidden without a button to show them. | Real |
| F-06 | Headings stay folded, and the view stays at the same place, when the document is saved or another tab is shown for a while. | Real |
| F-07 | When rendering is turned off or the language is changed, everything is unfolded and no button is left. | Real |
| F-08 | A folded heading has a line below it, as in other languages, also when it is drawn enlarged. Folding does not change the document. | Real |

## Body text (T)

| No. | Rule | Check |
|---|---|---|
| T-01 | The marks of bold, italic, strikethrough (`~` or `~~`) and inline code are hidden, including when they are nested. | Unit |
| T-02 | Which marks open and close emphasis follows CommonMark. Unclosed marks, `snake_case` and `*` used for multiplication are left as they are, and so is `==`, which is not standard. `\*` is shown as the character `*`. | Unit |
| T-03 | Links and images hide the address and show a symbol instead. Brackets that are not links are left as they are. Addresses written as `<https://...>`, `https://...` or `www....` are links too. | Unit |
| T-04 | Only the marks of what the caret is in or next to are shown, dimmed: those of one bold text, link, inline code, list mark, checkbox, quote mark and so on, on all lines it spans. The rest of the line stays rendered, and bold, italic and colors stay. The marks of a heading or horizontal rule appear when the caret is anywhere in its line, the underline of a heading also when it is in the text above (H-17), and those of a code block when it is anywhere in the block (B-12). A row of a table shows all of its source (G-04). The arrow keys pass every character of the marks that appear. | Unit, Real |
| T-05 | Selected text in one line shows the marks of everything that it touches. If it spans several lines, all of these lines are shown as source. | Real |
| T-06 | When "Show source on caret line" is off, no marks appear at the caret. Selected text still shows its marks, because Scintilla cannot delete hidden characters. | Real |
| T-07 | Even if the first click reveals hidden marks and the text shifts sideways, further clicks select the word or line that was first clicked. | Real |
| T-08 | Emphasis, inline code, links and HTML tags can span the lines of a paragraph, and all of its lines are updated when one of them changes. A paragraph of more than 256 lines is handled in parts of 256. | Unit, Real |
| T-09 | `[text][label]`, `[label][]` and `[label]` are links if the label is defined anywhere in the document. The case of A to Z and the amount of space do not matter. When a definition is added or removed, the links that use it change at once. | Unit, Real |
| T-10 | A definition `[label]: address "title"` is dimmed, not hidden. It cannot be in a code block or in the middle of a paragraph. | Unit |
| T-11 | A character reference such as `&copy;`, `&#169;` or `&#xA9;` is shown as its character, with the look of the text around it. All names of HTML 5 are known. It stays as written in code, addresses and HTML, if the name is unknown, and if it stands for a control character or for two characters. In an ANSI document only ASCII characters are replaced. One Notepad++ session has room for about 160 different combinations of character and style; further ones stay as written. | Unit, Real |
| T-12 | An email address such as `me@example.com` is a link, also with `mailto:` or `xmpp:` before it. | Unit |
| T-13 | Marks such as `*` and `_` are not interpreted where GitHub sees math: a paragraph that starts and ends with `$$`, the code in `` $`...`$ `` and a `math` code block. The paragraph can also be in a quote or list. As on GitHub, it is ordinary text if it contains a link, inline code or a closing HTML tag, and a mark such as the `*` in `$a*b*c$` is still a mark. Formulas are drawn as described under [Math](#math-m). | Unit |
| T-14 | Double-clicking a link or image opens its address, wherever it is written: in the text, a heading, a table or a definition used by `[text][label]`. In an image inside a link, the link counts. An address is opened only once, also where Notepad++ opens it by itself. Double-clicking beside the text or dragging opens nothing. | Unit, Real |
| T-15 | `http`, `https` and `mailto` addresses open in the program Windows uses for them. An address relative to the document opens that file in Notepad++, a folder in Explorer, and a picture or PDF in its own program. Nothing is ever run: other schemes, drives, absolute and network paths are not opened, and the status bar says so. | Unit, Real |
| T-16 | An address with `#name` goes to the heading that GitHub gives this name, in this document or in the file that is opened: small letters, no punctuation, `-` for each space, and `-1`, `-2` for repeated headings. | Unit, Real |
| T-17 | A footnote `[^label]` that is defined anywhere by `[^label]: text` is shown as a number such as `[1]`, both at the reference and at its text. As on GitHub, the numbers follow the order of the first references, and the case of A to Z does not matter. They change at once when the document does. If a number has more digits than `^` and its label have characters, it is not shown, and the footnote stays as written. Without a definition the reference stays as written, and a definition without a reference is only dimmed. If a footnote is defined more than once, only the first definition counts, and the others are only dimmed too. The text goes on in lines indented by 4 columns and can contain other blocks. | Unit, Real |
| T-18 | Double-clicking a footnote number moves the caret to the text of the footnote, and double-clicking the number there moves it back to the first reference. | Unit, Real |
| T-19 | After **Replace All**, tables and footnotes show the new text at once, without another edit. | Real |

## Blocks (B)

| No. | Rule | Check |
|---|---|---|
| B-01 | The marks of bullet lists and task lists (`[ ]`, `[x]`) are replaced with symbols. List items can contain quotes, headings and other blocks. | Unit |
| B-02 | Quote marks and GitHub's five kinds of callout are handled. As on GitHub, the callout mark must be alone on the first line with text of a quote that is not inside another quote or a list, and the quote must go on below it. Anything else is left as it is. | Unit |
| B-03 | Markdown is not interpreted inside a code block. Only a line with the same character, repeated at least as many times, closes the block. A code block in a quote or list item also ends with it. | Unit |
| B-04 | `---` on the first line starts front matter; any other `---` that is not below text is a horizontal rule. A horizontal rule does not affect the next line. | Unit |
| B-05 | Unfinished syntax and empty lines never cause a hang, and every byte gets exactly one style. | Unit |
| B-06 | A line indented 4 or more columns is a code block, unless it continues a paragraph. In a list, the columns are counted from the text of the item. | Unit |
| B-07 | By default tasks show a checkbox like GitHub's: an outlined box for an open task and a filled box with a check mark for a finished one. It is drawn, so it looks the same in any font. A symbol chosen in the settings is shown instead. | Unit, Real |
| B-08 | A document looks the same with Windows (CRLF) and Unix (LF) line endings. | Unit |
| B-09 | An HTML block follows CommonMark: Markdown is not interpreted in it, and only its tags and comments are dimmed. It starts with a block tag such as `<div>`, a tag alone on its line, a comment, `<pre>`, `<script>` and so on. It ends at a blank line, or at its closing mark for comments, `<pre>` and the like, and also with the quote or list item it is in. | Unit |
| B-10 | Clicking a checkbox and releasing the button on it changes `[ ]` to `[x]`, and `[x]` to `[ ]`. Nothing else in the document changes, the caret does not move, and one undo takes it back. A checkbox shown as source because the caret is next to it and a read-only document do not change. | Real |
| B-11 | The bar of a callout has the color of its kind down to the end of the quote, also next to blank lines, lists, code and tables in it. The text keeps its color, and quotes inside the callout keep the usual bar. | Unit, Real |
| B-12 | While the caret is anywhere in a fenced code block, also one with the language `math` or `mermaid`, both its opening and its closing marks are shown. They are hidden again when the caret leaves the block. | Unit, Real |

## Tables (G)

Tables follow the [GitHub Flavored Markdown spec](https://github.github.com/gfm/#tables-extension-). G-07 was removed.

| No. | Rule | Check |
|---|---|---|
| G-01 | `\|` separates cells, also inside inline code. Only a `\` right before it (`\\|`) keeps it in the cell. | Unit |
| G-02 | The `:` in the delimiter row sets the column alignment. A row that is not a delimiter row is not taken for one. A delimiter row needs at least one `\|` or `:`. | Unit |
| G-03 | The line below the header stays visible when the caret is in the row below it. | Real |
| G-04 | The row with the caret or selected text is shown as source: all of its cells, with the `\|` and spaces, as the editor shows them without a grid. The header and the delimiter row are one row here, so both are shown when the caret is in either of them. The other rows stay in the grid. When the caret leaves, the row is drawn in the grid again. | Real |
| G-05 | Clicking the top border moves the caret to the header row, a border between rows to the row below, and the bottom border to the line after the table. | Real |
| G-06 | Backspace at the very start of the line after a table deletes the closing `\|` of the last row instead of joining the lines. | Unit, Real |
| G-08 | The `\|` at the start and end of a row may be left out. The header decides the number of columns: missing cells are drawn empty, and extra cells are not shown. | Unit, Real |
| G-09 | A table ends only at a blank line or where another block starts (heading, quote, list, code block, horizontal rule, HTML). A line of text without any `\|` is a row too. In a list, a table ends where the list does. | Unit, Real |
| G-10 | A table can be inside a quote or a list item, also when it starts on the line of the list mark. The marks of the quote or list stay visible to the left of the grid. The table ends with the quote or list item. | Unit, Real |
| G-11 | In the row shown as source, the Left and Right keys and Backspace and Delete work as in any other text, also on a `\|`. Up and Down stay in the column, at the same place in the text. | Real |
| G-12 | When "Show source on caret line" is off, the row with the caret stays in the grid. Left and Right then go from the text of one cell to the next and from the last cell to the end of the row, and Backspace at the start and Delete at the end of a cell do nothing, so that a `\|` that is not visible is never deleted. | Real |
| G-13 | The caret in a row that stays in the grid (G-12) is drawn where text will be typed, also in an empty cell and at both ends of a row, in a quote or list too. The view scrolls sideways if it would be outside the window. | Real |
| G-14 | In the grid the header takes the lines of both the header and the delimiter row, and its background fills them. Every other row takes its own line. | Real |
| G-15 | The lines of the grid do not cut off the text, also in fonts with tall characters such as Korean ones. The text of the header is in the middle of its two lines, and a click in either of them goes to the header. In the other rows the text is where the editor has it, and moves only as far as the lines require. If a very small font leaves too little space, the underline of a link stays rather than the top of tall characters. | Real |

## Diagrams (D)

Diagrams are drawn by [Mermaid](https://mermaid.js.org/), which is part of the DLL, in a hidden Microsoft Edge WebView2.

| No. | Rule | Check |
|---|---|---|
| D-01 | A code block whose language is `mermaid` is shown as its diagram. As on GitHub, the case of the name does not matter, more words can follow it, and the block can be in a quote or list. A block without a closing mark stays code. | Unit, Real |
| D-02 | A diagram taller than its code gets empty rows below the block. They are only on screen, not in the document. | Real |
| D-03 | While the caret or the selection is in the block, its code is shown. The rows below stay, so the text after it does not move. When the caret leaves, the changed diagram appears. | Real |
| D-04 | Clicking a diagram moves the caret into its code. | Real |
| D-05 | If the diagram is not valid, the code is shown without empty rows. | Real |
| D-06 | A diagram wider than the window is made to fit, and follows the size of the window. | Real |
| D-07 | A diagram cannot load anything from the network or run a script. | Real |
| D-08 | The browser starts only when a diagram, formula or SVG image is shown for the first time, and ends with Notepad++. | Real |

## Math (M)

Formulas are drawn by [MathJax](https://www.mathjax.org/), which GitHub uses too. It is in the DLL and runs in the hidden browser that draws the diagrams (D-08).

| No. | Rule | Checked by |
|---|---|---|
| M-01 | A paragraph that is math (T-13) and a code block whose language is `math` are shown as their formula, also in a quote or list. A paragraph of several `$$` formulas with nothing but spaces or line breaks between them is shown as these formulas, one below the other. A formula in a sentence, heading or table stays as written, and so does a paragraph with other text between its formulas or a code block without a closing mark. | Unit, Real |
| M-02 | The formula is centered, or in a list starts where the text of the item starts, and has the size and color of the text. One wider than the window is made to fit, and follows the size of the window. | Real |
| M-03 | While the caret or selected text is on one of its lines, or on another line of the same paragraph, the source is shown there and the formula right below it, as for an image (I-02). The formula follows what is typed. While that is not valid, the last valid one stays. | Real |
| M-04 | Clicking a formula moves the caret into its source. | Real |
| M-05 | If the formula is not valid or has an unknown command and the caret is not in it, the source is shown without empty rows. If one of several formulas in a paragraph is not valid, the source of all of them is shown. | Real |
| M-06 | A formula cannot load anything or contain links or HTML (`\href`, `\style`). A command defined in a formula exists only in that formula. | Real |
| M-07 | A formula between `$$` is drawn from its text as written. GitHub first handles the text as Markdown, so there `\\` within a line, `\{` or `\,` loses a backslash and `*` can be changed. In a list without blank lines, GitHub shows a formula of several lines, or one with `*` marks, as text. A `math` code block is the same in both. | Unit |
| M-08 | The lines and the frame of a table in a formula (`array` with `\|`, `:`, `\hline` or `\hdashline`) are drawn, solid or dashed, and do not cover what is in it. | Real |

## Images (I)

| No. | Rule | Check |
|---|---|---|
| I-01 | An image on a line of text that has only images is shown there if its address is a file relative to the document. The line can be in a quote or list, and the image can be in a link. An image between other text, in a heading or in a table is shown as a symbol (T-03). | Unit, Real |
| I-02 | The image takes empty rows below its line, which are only on screen. While the caret or selected text is on the line, its source is shown there and the image right below it. With the mouse, this happens when the button is released. When the caret leaves, the image takes the place of the source again. | Real |
| I-03 | An image with a web address is not loaded unless that was turned on (I-09), so opening a document contacts no server. If the file is missing or cannot be read, the symbol is shown without empty rows. | Real |
| I-04 | An image wider than the window is made to fit, and follows the size of the window. | Real |
| I-05 | Clicking an image moves the caret to its line. Double-clicking it opens its address, or that of the link around it (T-14). | Real |
| I-06 | When the file changes, the new image appears the next time the editor is drawn. | Real |
| I-07 | An SVG file is shown too, drawn by the hidden browser that draws the diagrams (D-08). Scripts in it do not run, and it cannot load anything. Without the browser, the symbol is shown. | Real |
| I-08 | Images on one line are shown side by side and continue below when the window is too narrow. As on GitHub, so are those on the next lines of the same paragraph, unless a line ends with two spaces or `\`. While the caret is on one of these lines, the source of all of them is shown, with the images below the last one. If only some images can be shown, the others are shown as their text. | Unit, Real |
| I-09 | **Load web images** in the menu shows images with an `https` address too. It is off when Notepad++ starts. No cookies, sign-in or address of the document are sent, a redirect cannot lead to an address without `https`, an image has at most 10 MB, and images are kept only in memory. Addresses with `http` are never loaded. | Unit, Real |

## Settings (S)

| No. | Rule | Check |
|---|---|---|
| S-01 | The default symbols use only ASCII, so that they show in any font. Checkboxes are drawn (B-07). | Unit |
| S-02 | Every style is connected to one settings item. | Unit |
| S-03 | Light and dark screens each use matching colors. | Unit |
| S-04 | Only the items written in the file change; the rest keep their defaults. | Unit |
| S-05 | `custom` takes precedence over `elements`. | Unit |
| S-06 | Saving `custom` does not change any other character in the file. | Unit |
| S-07 | If the JSON syntax is wrong, nothing is changed or saved, and the screen shows the defaults. | Unit, Real |
| S-08 | The `rendercustom.json` in the `NppInlineMarkdown` folder of the plugin settings folder of Notepad++ (`plugins\Config`) is applied to the screen. A file next to the DLL is not read. | Real |
| S-09 | The **Custom...** window is in Korean when Notepad++ is, and in English with any other language of Notepad++. The language of Windows does not matter. Colors are shown by names, not by the short forms of the file such as `fg`. | Real |
| S-10 | The **Custom...** window saves to that file, and makes its folder if there is none. Nothing is written next to the DLL, where a normal user cannot write under `Program Files` and an update removes every file. | Real |

## Plugin (P)

| No. | Rule | Check |
|---|---|---|
| P-01 | When "Render Markdown inline" is off, everything looks exactly as it does without the plugin, also after the caret moves. | Real |
| P-02 | A tab that was hidden when rendering was turned off also looks exactly as it does without the plugin. | Real |
| P-03 | When the same document is open in both views, turning rendering off restores both. | Real |
| P-04 | Turning rendering on again looks exactly as it did before it was turned off. | Real |
| P-05 | A document whose Notepad++ language is not Markdown is not touched, whatever its extension. | Real |
| P-06 | Rendering, and turning it on or off, does not change the document text or its saved state. | Real |
| P-07 | When Notepad++ is closed, its process ends and does not stay behind. | Real |
| P-08 | When the same document is open in both views, only the caret and the selection of the view used last decide how many rows headings, formulas and images take. The two views do not keep changing it back and forth. | Real |
| P-09 | A document is rendered only while its language is Markdown and "Render Markdown inline" is on. Changing the language gives the original look of that language, and changing back to Markdown renders it again. | Real |
| P-10 | When the two views show different documents, each view follows the language of its own document. | Real |
| P-11 | When another program forces Notepad++ to exit without closing its window, it does not crash while exiting. | Real |
| P-12 | The menu of the plugin is named `Markdown Inline`, the name it has in the plugin list. The DLL and its folder are named `NppInlineMarkdown`. | Real |

## Fixed problems and how they are kept fixed

If a problem that was already fixed comes back, the tests below fail.

| Problem | Rule |
|---|---|
| The delimiter row disappeared when the caret was in a row next to it | G-03 |
| The process stayed behind after Notepad++ was closed | P-07 |
| Notepad++ crashed while exiting when it was forced to exit | P-11 |
| Headings of every level took the same number of lines | H-04 |
| A heading stuck to the top of its two lines | H-05 |
| The empty rows below selected headings stayed | H-15 |
| Double-clicking an enlarged heading did not select a word | H-12 |
| Colors and backgrounds stayed after rendering was turned off | P-01, P-02, P-03 |
| A document was still rendered after its language was changed from Markdown | P-05, P-09 |
| Many nested links on one line, such as `[[[a](u)](u)](u)`, took twice as long with every level | B-05 |
| Symbols missing from the font were shown as boxes | S-01 |
| Footnotes were shown as `[` without their number, because Scintilla shows only one character in place of hidden text | T-17 |
| The lines of a table cut off the top of Korean text | G-15 |
| After Replace All, tables and footnotes showed the old text | T-19 |
| The settings could not be saved under `Program Files`, and an update removed them | S-08, S-10 |

## Order of work for a change

1. Write the behavior to change in this document and in the [Korean version](BEHAVIOR.ko.md). New behavior gets a new number; a removed number is never used again.
2. Write a test with the same number and first see it **fail on the code before the fix**. If it does not fail, the test does not reproduce the problem.
3. Fix the code and run all the tests. If another number fails, this change broke that rule.
4. Add the fixed problem to the table above, in both versions.

## Running the tests

```powershell
pwsh test/run_tests.ps1 -NppExe "C:/Program Files/Notepad++/notepad++.exe"
```

| Option | What it does |
|---|---|
| `-NppExe` | The program used for the real Notepad++ tests. Without it, only the unit tests run. |
| `-Filter "*H06*"` | Runs only the tests whose names match. |
| `-Repeat 5` | Runs the tests several times to find problems that happen only sometimes. |
| `-Plugin <DLL>` | Tests another DLL instead of the one just built. Use it to see whether a problem occurs in an earlier version. |

When a real test fails, the screen (`.bmp`) and state (`.txt`) at that moment are left in `build/test-output` under the test's name.
The real tests run on a separate desktop that is not visible, so you can use the keyboard and mouse while they run.
On Windows Server, WebView2 does not start there, so the tests of diagrams, formulas and images use the visible desktop.
