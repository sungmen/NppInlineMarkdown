# 개발

[English](DEVELOPMENT.md) | 한국어

빌드 방법은 [README](../README.ko.md#빌드)에 있습니다.

## 릴리스 파일

배포할 파일을 만들려면 변경을 모두 커밋한 뒤 폴더마다 실행합니다.

```powershell
cmake --build build --config Release --target release
cmake --build build-x86 --config Release --target release
cmake --build build-arm64 --config Release --target release
```

`dist`에 네 파일이 생기며, 반드시 함께 배포해야 합니다.

- `NppInlineMarkdown-<버전>-x64.zip`, `-x86.zip`, `-arm64.zip`: DLL과 `LICENSE`, `THIRD_PARTY_NOTICES.md`, MathJax의 라이선스
- `NppInlineMarkdown-<버전>-source.zip`: GPL이 요구하는 같은 버전의 소스 코드

## 소스 구조

항목마다 선언을 담은 헤더와 동작을 담은 `.cpp`가 있습니다. 경로가 곧 네임스페이스입니다.
`src/markdown/heading.h`는 `markdown::heading`을, `src/view/view.h`는 `view`를 선언합니다.
예를 들어 제목을 고치려면 이름이 `heading`인 파일들을 봅니다.

| 단위 | 문법 분석 `src/markdown` | 편집창 적용 `src/view` | 덧그리기 `src/overlay` |
|---|---|---|---|
| 공통 | `markdown` | `view` | `overlay`, `canvas` |
| 본문 글자 | `text`, `link`, `entity`, `paragraph`, `references` | `text` | `text` |
| 제목 | `heading` | `space` | `heading` |
| 표 | `table` | - | `table` |
| 다이어그램, 수식, 그림 | `fence`, `paragraph`, `image` | `space` | `picture` |
| 체크박스 | `block` | `text` | `checkbox` |
| 접기 | `heading` | `fold` | - |
| 수평선 | `block`, `marks` | `rule` | - |
| 커서와 선택 | - | `view` | `caret`, `selection` |

| `src` 안의 파일 | 네임스페이스 | 역할 |
|---|---|---|
| `common/ascii.h` | `common::ascii` | ASCII 문자의 종류 |
| `common/encoding` | `common::encoding` | UTF-16과 문서 인코딩 사이의 글자 변환 |
| `common/message_window` | `common::message_window` | 다른 스레드의 메시지를 받는 숨은 창 |
| `editor/editor` | `editor` | Scintilla 편집창 하나를 부르는 도구 |
| `editor/space` | `editor::space` | 줄 아래의 빈 행 (주석 annotation으로 만듦) |
| `notepad/document` | `notepad::document` | Notepad++의 각 창이 보여주는 문서와 그 폴더 |
| `notepad/language` | `notepad::language` | 문서의 언어가 Markdown인지 확인, 끌 때 Notepad++의 원래 언어 강조로 되돌리기 |
| `markdown/markdown` | `markdown` | 스타일, 줄마다 이어지는 상태, 문서 전체에 대해 아는 것 |
| `markdown/block` | `markdown::block` | 줄 단위 문법: 머리말, 코드 블록, 인용, 콜아웃, 수평선, 목록 |
| `markdown/marks` | `markdown::marks` | 목록, 각주, 수평선을 시작하는 기호 |
| `markdown/heading` | `markdown::heading` | 제목 줄과 링크가 쓰는 제목 이름 |
| `markdown/table` | `markdown::table` | 표의 셀과 정렬, 표의 원문 줄 |
| `markdown/html` | `markdown::html` | HTML 블록과 태그의 시작과 끝, HTML 블록의 줄 |
| `markdown/text` | `markdown::text` | 굵게, 기울임, 취소선, 인라인 코드, 링크, 그림, 주소 |
| `markdown/link` | `markdown::link` | 링크를 이루는 주소, 제목, 이름, 참조 정의 |
| `markdown/entity` | `markdown::entity` | 문자 참조. HTML 5의 이름은 `entities.inc`에 있음 |
| `markdown/paragraph` | `markdown::paragraph` | 문단의 줄들을 이어 붙이고, 위치에 있는 링크와 수식을 찾음 |
| `markdown/references` | `markdown::references` | 문서의 참조 정의와 각주를 모음 |
| `markdown/fence` | `markdown::fence` | 코드 블록 전체와 그 언어 찾기 |
| `markdown/image` | `markdown::image` | 그림만 있는 줄 찾기 |
| `view/view` | `view` | 커서와 선택 상태, 공통 옵션 |
| `view/text` | `view::text` | 색, 글꼴 모양, 기호 스타일 |
| `view/space` | `view::space` | 큰 제목, 다이어그램, 수식, 그림에 빈 행이 필요한 줄 |
| `view/fold` | `view::fold` | 제목 단위 접기 |
| `view/rule` | `view::rule` | 수평선 |
| `overlay/overlay` | `overlay` | 투명 창, 갱신, 마우스와 키 처리 |
| `overlay/canvas` | `overlay::canvas` | 그리기에서 함께 쓰는 것: Direct2D, 비트맵, 한 줄의 치수 |
| `overlay/text` | `overlay::text` | 글자 배치와 그리기, 좌표를 원문 위치로 변환 |
| `overlay/selection` | `overlay::selection` | 선택한 글과 커서가 있는 줄 |
| `overlay/caret` | `overlay::caret` | 커진 제목과 표 안의 커서, 입력기 창의 위치 |
| `overlay/heading` | `overlay::heading` | 큰 제목 |
| `overlay/table` | `overlay::table` | 표 격자, 열 너비, 표 안에서 움직이는 키 |
| `overlay/checkbox` | `overlay::checkbox` | 할 일 목록의 체크박스 |
| `overlay/picture` | `overlay::picture` | 다이어그램, 수식, 그림 |
| `media/picture` | `media::picture` | 그림 읽기, 다이어그램, 수식, 그림을 보관하기 |
| `media/browser` | `media::browser` | 숨겨진 브라우저에서 Mermaid 다이어그램, 수식, SVG 그림 그리기. 페이지는 `browser.html` |
| `media/image` | `media::image` | 그림을 다른 스레드에서 읽기 |
| `media/web` | `media::web` | 웹 그림 내려받기 |
| `settings/settings` | `settings` | `rendercustom.json` 파일 읽기와 쓰기. 기본값은 DLL에 내장됨 |
| `settings/theme` | `settings::theme` | 색, 기호, 크기 값과 JSON 해석 |
| `settings/dialog` | `settings::dialog` | Custom 창 |
| `settings/items` | `settings::items` | Custom 창의 항목과 기호 후보 |
| `link/address` | `link::address` | 링크 주소가 가리키는 곳과 GitHub가 제목에 붙이는 이름 |
| `link/open` | `link::open` | 웹 주소, 파일, 제목 열기 |
| `plugin.cpp` | `plugin` | Notepad++ 연결: 내보내는 함수, 메뉴, 알림 처리 |

`common`, `markdown`, `settings/theme`, `link/address`, `media/web`는 Notepad++나 Scintilla에 의존하지 않아 `test/unit`에서 따로 시험합니다.

## 동작 규정과 테스트

플러그인이 지켜야 하는 동작은 [BEHAVIOR.ko.md](BEHAVIOR.ko.md)에 번호로 정리되어 있고, 규정마다 같은 번호의
[GoogleTest](https://github.com/google/googletest) 테스트가 있습니다. 동작을 고치면 영어판과 한국어판의 규정, 테스트를 함께 고칩니다.

```powershell
pwsh test/run_tests.ps1 -NppExe "C:/Program Files/Notepad++/notepad++.exe"
pwsh test/run_tests.ps1 -Arch x86 -NppExe "<32비트 Notepad++ 폴더>/notepad++.exe"
pwsh test/run_tests.ps1 -Arch arm64 -NppExe "<ARM64 Notepad++ 폴더>/notepad++.exe"
```

ARM64가 아닌 PC에서 `-Arch arm64`는 빌드만 합니다.

[GitHub Actions](../.github/workflows/build.yml)는 PR을 올리거나 `main`이 바뀔 때마다 x64, x86, ARM64에서 같은 테스트를 실행합니다.
통과하면 실행 페이지에서 릴리스 파일을 7일 동안 받을 수 있습니다.

| 파일 | 확인하는 것 |
|---|---|
| `test/unit/markdown_*_test.cpp` | 문법 분석, 항목마다 한 파일 (`test/unit`은 모두 Notepad++ 없이 실행) |
| `test/unit/table_test.cpp`, `theme_test.cpp`, `link_test.cpp`, `web_test.cpp` | 표 구조, 설정, 주소, 내려받기 |
| `test/unit/spec_test.cpp` | 규정과 테스트가 빠짐없이 짝을 이루는지, 영어판과 한국어판의 규정 목록이 같은지 |
| `test/unit/markdown_tools` | 문법 테스트가 함께 쓰는 도구 |
| `test/notepad/*_test.cpp` | 임시 폴더에 복사한 실제 Notepad++에서의 동작, 항목마다 한 파일 |
| `test/notepad/notepad`, `real` | Notepad++를 실행하고 조작하는 도구, 테스트 묶음이 함께 쓰는 것 |
| `test/testMDFile` | Notepad++에서 눈으로 확인하는 기능별 문서. `sample.ko.md`에는 모든 기능이 조금씩 있음 |

GoogleTest는 처음 구성할 때 내려받으며 플러그인 DLL에는 들어가지 않습니다. `-DBUILD_TESTING=OFF`로 테스트를 뺄 수 있습니다.

## 설정 파일

모양과 색의 기본값은 DLL에 내장된 [src/settings/rendercustom.json](../src/settings/rendercustom.json)에서 옵니다.
바꾸려면 `%APPDATA%\Notepad++\plugins\Config\NppInlineMarkdown\`(포터블 Notepad++에서는 `plugins\Config\NppInlineMarkdown\`)에
`rendercustom.json`을 두고 바꿀 항목만 적습니다.

```json
{
  "elements": {
    "bullet1": { "glyph": "▶", "color": "#FF8800" },
    "heading1": { "color": "red", "background": "red", "tint": 14 }
  }
}
```

- `color`, `background`: `#RRGGBB`, `colors`에 있는 이름(`light`와 `dark` 값), 또는 `fg`, `bg`, `dim`
- `tint`: `background`를 편집창 배경에 섞는 세기 (0~100, 기본값 100)
- `scale`: 제목의 글자 크기, 퍼센트 (100~200, 기본값 100)
- `glyph`: 대신 보여줄 모양, 한 글자. 문서 인코딩으로 나타낼 수 없으면 `fallback`을 씁니다.
  `taskUnchecked`와 `taskChecked`에서 `box`는 체크박스를 그립니다(기본값).

탭을 바꾸거나 파일을 저장하면 설정 파일을 다시 읽습니다. JSON이 잘못되어 있으면 기본값을 씁니다.
**Custom...** 창에서 고른 값은 `custom` 부분에 저장되며, `elements`보다 우선합니다.
