# NppInlineMarkdown

[English](README.md) | 한국어

별도 미리보기 창 없이 Notepad++ 편집창에서 Markdown을 바로 렌더링하는 플러그인입니다.
[CommonMark](https://spec.commonmark.org/)와 [GitHub Flavored Markdown](https://github.github.com/gfm/)을 따릅니다.

![Notepad++에서 본 NppInlineMarkdown](dist/screenshot.ko.png)

## 기능

- 제목, 굵게, 기울임, 취소선, 인라인 코드, 링크
- 목록, 할 일 목록, 인용문, 콜아웃, 각주, 코드 블록
- 격자로 보이는 표
- Mermaid 다이어그램, 수식(LaTeX), 이미지
- 제목별 접기
- 밝은 테마와 어두운 테마, 기호·색·제목 크기 변경

커서가 있는 곳은 Markdown 원문이 나타나므로 평소처럼 편집할 수 있습니다.

## 설치

1. [Releases](https://github.com/sungmen/NppInlineMarkdown/releases)에서 Notepad++에 맞는 zip을 내려받습니다: `x64`, `x86`(32비트), `arm64`
2. Notepad++를 닫고 `NppInlineMarkdown.dll`을 `<Notepad++>\plugins\NppInlineMarkdown\`에 복사합니다.
   DLL의 **속성**에 **차단 해제**가 보이면 선택하고 **확인**을 누릅니다. 그대로 두면 Windows가 Notepad++에서 불러오지 못하게 막을 수 있습니다.
3. Notepad++를 시작하고 Markdown 파일을 엽니다.

다이어그램, 수식, SVG 이미지에는 Windows 11에 포함된 Microsoft Edge WebView2가 필요합니다.

x64의 Notepad++ 8.9.9.1에서 직접 사용하며 테스트했습니다. x86과 ARM64는 GitHub Actions의 실제 Notepad++ 8.9.9.1에서 자동 테스트로만 확인했습니다.

## 사용법

`.md`와 `.markdown` 파일은 자동으로 렌더링됩니다. 다른 파일은 **언어** 메뉴에서 Markdown을 선택하세요.

- 체크박스를 클릭하면 상태가 바뀝니다.
- 링크를 더블클릭하면 열립니다.
- 제목 옆 접기 여백을 클릭하면 접힙니다.

**플러그인 > Markdown Inline** 메뉴에는 다음 항목이 있습니다.

| 메뉴 | 설명 |
|---|---|
| **Render Markdown inline** | 렌더링 켜기/끄기 |
| **Show source on caret line** | 커서가 있는 곳에 Markdown 원문 표시 |
| **Load web images** | 웹 이미지 불러오기. Notepad++를 시작할 때마다 꺼져 있음 |
| **Custom...** | 기호, 색, 제목 크기 변경 |

설정은 `%APPDATA%\Notepad++\plugins\Config\NppInlineMarkdown\rendercustom.json`에 저장됩니다. 포터블 Notepad++에서는 그 안의 `plugins\Config\NppInlineMarkdown\`에 저장됩니다.
직접 수정하는 방법은 [설정 파일](docs/DEVELOPMENT.ko.md#설정-파일)을 참고하세요.

## 빌드

CMake 3.20 이상과 C++ 워크로드가 설치된 Visual Studio가 필요합니다.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

32비트는 `-A Win32`, ARM64는 `-A ARM64`를 사용하고 빌드 폴더를 따로 지정합니다.
소스 구조, 테스트, 릴리스 파일은 [개발 문서](docs/DEVELOPMENT.ko.md)를, 자세한 동작은 [동작 규정](docs/BEHAVIOR.ko.md)을 참고하세요.

## 로드맵

- [ ] 코드 블록 구문 강조
- [ ] 문장 속 수식과 이미지 표시
- [ ] 표 원문의 열 간격 정리
- [ ] 목차
- [ ] 단축키
- [ ] 다시 시작해도 메뉴 설정 유지
- [ ] 플러그인 관리자 등록

## 라이선스

Copyright (C) 2026 sungmen (spe0678@gmail.com)

[GPL-3.0-or-later](LICENSE)

이 프로젝트는 다음 라이브러리를 사용합니다. 전체 고지는 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)를 참고하세요.

| 라이브러리 | 저작권 | 라이선스 |
|---|---|---|
| [Scintilla](https://www.scintilla.org/) | Copyright 1998-2021 Neil Hodgson | [Scintilla](THIRD_PARTY_NOTICES.md#scintilla) (HPND) |
| [Notepad++](https://github.com/notepad-plus-plus/notepad-plus-plus) | Copyright (C) 2024 Don HO | GPL-3.0-or-later |
| [Mermaid](https://github.com/mermaid-js/mermaid) 13.0.0 | Copyright (c) 2014 - 2026 Knut Sveidqvist | [MIT](third_party/mermaid/LICENSE) |
| [MathJax](https://github.com/mathjax/MathJax) 3.2.2 | Copyright (c) The MathJax Consortium | [Apache-2.0](third_party/mathjax/LICENSE) |
| [Microsoft Edge WebView2 SDK](https://www.nuget.org/packages/Microsoft.Web.WebView2) 1.0.4443.33 | Copyright (C) Microsoft Corporation | [BSD-3-Clause](THIRD_PARTY_NOTICES.md#microsoft-edge-webview2-sdk) |
| [GoogleTest](https://github.com/google/googletest) 1.17.0 | Copyright 2008, Google Inc. | BSD-3-Clause |
| [CommonMark Spec](https://spec.commonmark.org/0.31.2/) 0.31.2 | Copyright (C) 2014-16 John MacFarlane | [CC-BY-SA-4.0](THIRD_PARTY_NOTICES.md#commonmark-spec) |
