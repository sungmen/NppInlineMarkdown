# NppInlineMarkdown

English | [한국어](README.ko.md)

A Notepad++ plugin that renders Markdown directly in the editor, without a preview pane.
It follows [CommonMark](https://spec.commonmark.org/) and [GitHub Flavored Markdown](https://github.github.com/gfm/).

![NppInlineMarkdown in Notepad++](dist/screenshot.png)

## Features

- Headings, bold, italic, strikethrough, inline code and links
- Lists, task lists, quotes, callouts, footnotes and code blocks
- Tables drawn as a grid
- Mermaid diagrams, math (LaTeX) and images
- Folding by heading
- Light and dark themes, with symbols, colors and heading sizes that can be changed

The Markdown source appears where the caret is, so you can edit as usual.

## Installation

1. Download the zip for your Notepad++ from [Releases](https://github.com/sungmen/NppInlineMarkdown/releases): `x64`, `x86` (32-bit) or `arm64`.
2. Close Notepad++ and copy `NppInlineMarkdown.dll` to `<Notepad++>\plugins\NppInlineMarkdown\`.
   If the **Properties** of the DLL show **Unblock**, check it and choose **OK**. Otherwise Windows may keep Notepad++ from loading it.
3. Start Notepad++ and open a Markdown file.

Diagrams, math and SVG images need Microsoft Edge WebView2, which is part of Windows 11.

Used and tested by hand with Notepad++ 8.9.9.1 on x64. x86 and ARM64 are checked only by automated tests, which run in a real Notepad++ 8.9.9.1 on GitHub Actions.

## Usage

Files with `.md` and `.markdown` are rendered automatically. For other files, choose Markdown in the **Language** menu.

- Click a checkbox to change it.
- Double-click a link to open it.
- Click the fold margin next to a heading to fold it.

The **Plugins > Markdown Inline** menu has these options:

| Menu | Description |
|---|---|
| **Render Markdown inline** | Turns rendering on or off |
| **Show source on caret line** | Shows the Markdown source where the caret is |
| **Load web images** | Loads images from the web. Off each time Notepad++ starts |
| **Custom...** | Changes symbols, colors and heading sizes |

The settings are saved in `%APPDATA%\Notepad++\plugins\Config\NppInlineMarkdown\rendercustom.json`, or in `plugins\Config\NppInlineMarkdown\` of a portable Notepad++.
See [Settings file](docs/DEVELOPMENT.md#settings-file) to edit it by hand.

## Build

Requires CMake 3.20 or later and Visual Studio with the C++ workload.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Use `-A Win32` for 32-bit and `-A ARM64` for ARM64, each with its own build folder.
See [Development](docs/DEVELOPMENT.md) for the source layout, tests and release files, and [Behavior rules](docs/BEHAVIOR.md) for the detailed behavior.

## Roadmap

- [ ] Syntax highlighting in code blocks
- [ ] Math and images inside a sentence
- [ ] Aligning the columns of a table's source
- [ ] Table of contents
- [ ] Keyboard shortcuts
- [ ] Keeping the menu options after a restart
- [ ] Listing in Plugins Admin

## License

Copyright (C) 2026 sungmen (spe0678@gmail.com)

[GPL-3.0-or-later](LICENSE)

This project uses the following libraries. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for the full notices.

| Library | Copyright | License |
|---|---|---|
| [Scintilla](https://www.scintilla.org/) | Copyright 1998-2021 Neil Hodgson | [Scintilla](THIRD_PARTY_NOTICES.md#scintilla) (HPND) |
| [Notepad++](https://github.com/notepad-plus-plus/notepad-plus-plus) | Copyright (C) 2024 Don HO | GPL-3.0-or-later |
| [Mermaid](https://github.com/mermaid-js/mermaid) 13.0.0 | Copyright (c) 2014 - 2026 Knut Sveidqvist | [MIT](third_party/mermaid/LICENSE) |
| [MathJax](https://github.com/mathjax/MathJax) 3.2.2 | Copyright (c) The MathJax Consortium | [Apache-2.0](third_party/mathjax/LICENSE) |
| [Microsoft Edge WebView2 SDK](https://www.nuget.org/packages/Microsoft.Web.WebView2) 1.0.4443.33 | Copyright (C) Microsoft Corporation | [BSD-3-Clause](THIRD_PARTY_NOTICES.md#microsoft-edge-webview2-sdk) |
| [GoogleTest](https://github.com/google/googletest) 1.17.0 | Copyright 2008, Google Inc. | BSD-3-Clause |
| [CommonMark Spec](https://spec.commonmark.org/0.31.2/) 0.31.2 | Copyright (C) 2014-16 John MacFarlane | [CC-BY-SA-4.0](THIRD_PARTY_NOTICES.md#commonmark-spec) |
