# NppInlineMarkdown

[English](README.md) | 한국어

별도 미리보기 창 없이 Notepad++ 편집창 안에서 마크다운을 바로 렌더링하는 플러그인입니다.
편집하는 동안에도 렌더링된 모습이 유지됩니다. 커서가 안에 있거나 바로 옆에 있는 것의 기호(`**`, `` ` `` 등)만 흐리게 나타납니다.
코드 블록 안에서는 시작과 끝 ` ``` `가 함께 나타납니다.
직접 입력하거나 체크박스를 누를 때를 빼고는 문서 내용을 바꾸지 않습니다.

렌더링은 표준 규격인 [CommonMark](https://spec.commonmark.org/)와
[GitHub Flavored Markdown](https://github.github.com/gfm/)(GFM)을 따릅니다. 규격에 없는 문법은 쓴 그대로 보입니다.

![Notepad++에서 본 NppInlineMarkdown](dist/screenshot.ko.png)

## 진행 상황

`[x]` 구현됨 · `[-]` 일부만 됨 · `[ ]` 목표 후보 (순서와 채택 여부는 미정)

### 현재 구현된 것

**글자와 링크**

- [x] 굵게, 기울임, 인라인 코드, `\*` 이스케이프. 강조 규칙은 CommonMark와 같음
- [x] 링크와 그림: 주소를 숨기고 기호로 표시
- [-] 그림만 있는 줄의 그림 표시(SVG 포함). 글 사이의 그림은 기호로 표시. 웹 그림은 켰을 때만 표시
- [x] 참조 링크 `[글][이름]`, `[이름]`. 정의는 흐리게 표시
- [x] 한 문단 안에서 여러 줄에 걸친 강조, 코드, 링크
- [x] 주소: `<https://...>`, `https://...`, `www....`, `me@example.com` 같은 이메일 주소
- [x] `&copy;`, `&#169;` 같은 문자 참조를 해당 문자로 표시
- [-] 수식(LaTeX)을 식 모양으로 그리기: `$$ ... $$` 문단과 `math` 코드 블록, 인용과 목록 안에서도. 문장 속의 `` $`...`$ ``는 쓴 그대로 표시
- [x] GitHub와 같은 번호로 보이는 각주 `[^1]`. 번호를 더블클릭하면 내용으로 갔다가 돌아옴
- [-] 취소선: 표와 큰 제목에서는 선을 긋고, 본문에서는 흐린 색으로만 표시
- [-] HTML 태그와 주석: 숨기지 않고 흐리게 표시

**블록**

- [x] 제목 1~6단계: 기본은 글자 크기만 바뀌고, 색과 배경은 선택 사항
- [x] 밑줄형 제목(`===`, `---`). 여러 줄로 된 것도 처리
- [x] 글머리 목록 4단계 기호, 번호 목록, GitHub와 비슷한 체크박스로 보이는 할 일 목록 (`[ ]` `[x]`)
- [x] 인용과 중첩 인용, 수평선, 머리말(front matter)
- [x] 목록과 인용 안의 인용, 제목, 코드 블록. 들여쓰기 코드 블록
- [x] 마크다운을 해석하지 않는 HTML 블록, 빈 줄이 들어 있는 주석
- [x] GFM과 같은 표: 격자, 열 너비 맞춤, 정렬, 창 너비에 맞춘 줄바꿈. 인용과 목록 안에서도 표시
- [x] 콜아웃 5종류: 막대를 종류별 색으로 표시
- [x] Mermaid 다이어그램(` ```mermaid `). 인터넷 연결 없이 그림
- [-] 코드 블록: 배경과 언어 이름만 표시하고, 언어별 구문 강조는 없음

**편집과 설정**

- [x] 커서가 닿은 것만 원문으로 표시하고, 제목, 표, 수식, 그림은 편집 중에도 유지
- [x] 체크박스를 눌러 할 일의 완료 표시 전환
- [x] 링크를 더블클릭해 웹 페이지나 파일 열기, 제목(`#이름`)으로 이동
- [x] 체크박스를 누를 때만 문서 내용을 바꿈, 끄면 Notepad++의 원래 모습으로 복원
- [x] Notepad++ 언어가 Markdown인 문서만 렌더링, 양쪽 창 지원
- [x] Notepad++의 접기 여백과 메뉴를 그대로 쓰는 제목 단위 접기. 다시 시작하면 접은 상태는 기억하지 않음
- [x] 밝은 화면과 어두운 화면, 기호·색·제목 크기를 바꾸는 Custom 창과 `rendercustom.json`
- [x] 동작 규정([docs/BEHAVIOR.ko.md](docs/BEHAVIOR.ko.md))과 1:1로 짝지은 자동 테스트

### 앞으로 목표로 할 수 있는 것

**1. 지금 구조에서 바로 넓힐 수 있는 것**

- [ ] 메뉴의 켜기/끄기 상태를 재시작 후에도 유지
- [ ] 본문 취소선에 실제 선 긋기
- [ ] 메뉴 명령에 기본 단축키 지정

**2. 편집을 돕는 기능** (사용자가 실행할 때만 문서를 바꿈)

- [ ] 표 원문의 열 간격 자동 정리
- [ ] 제목 목록(목차) 창

**3. 난도가 높은 것** (줄 높이나 외부 라이브러리 문제를 먼저 풀어야 함)

- [ ] 코드 블록의 언어별 구문 강조
- [ ] 문장 속의 수식과 그림을 그 자리에 그리기

**4. 배포**

- [x] 32비트(x86) 빌드
- [-] ARM64 빌드. 아직 테스트하지 않음
- [x] 릴리스 파일(zip)을 만드는 빌드 명령
- [ ] 자동 빌드와 테스트(CI)
- [ ] Notepad++ 플러그인 관리자(Plugins Admin) 등록

### 목표로 하지 않는 것 (초안)

- 별도 미리보기 창: 편집창 안에서 바로 보여주는 것이 이 플러그인의 목적입니다.
- 렌더링을 위해 문서 내용을 바꾸는 것
- `==강조==`, `[-]` 할 일, `[[위키 링크]]`처럼 CommonMark와 GFM에 없는 문법

## 기능

- 제목, 굵게, 기울임, 취소선(흐리게 표시), 인라인 코드
- 링크, 참조 링크, 그림, Mermaid 다이어그램, LaTeX 수식, 중첩 목록, 할 일 목록
- 인용과 `> [!NOTE]` 같은 콜아웃
- 열을 맞춰 격자로 그리는 표
- 코드 블록, 수평선, 머리말(front matter)
- 밝은 테마와 어두운 테마

다음 두 가지가 모두 켜져 있을 때만 문서를 렌더링합니다.

- Notepad++ **언어** 메뉴에서 문서의 언어가 Markdown (이름이 "Markdown"으로 시작하는 사용자 정의 언어)
- **플러그인 > Markdown Inline > Render Markdown inline**

Notepad++에는 "Markdown (preinstalled)"이 들어 있고 `.md`와 `.markdown` 파일에 자동으로 선택됩니다.
다른 파일은 **언어** 메뉴에서 직접 고르세요.

## 제목

제목은 단계가 내려갈수록 작아집니다. 1~6단계의 크기는 본문 글자의 180, 160, 145, 130, 115, 100%입니다.
기본으로는 크기와 굵기만 바뀝니다. 단계별 글자 색과 배경은 설정에서 고를 수 있습니다(아래 "사용자 설정").
배경 띠의 높이는 글자 높이와 같습니다. 한 줄에 들어가지 않는 큰 제목은 아래에 주석 줄을 하나 붙여 공간을 만들기 때문에
본문 줄 간격과 문서 내용은 바뀌지 않고, 늘어난 줄에는 줄 번호도 없습니다. 띠는 그 두 줄의 가운데에, 글자는 띠의 가운데에 놓입니다.
커서가 제목에 있으면 크기는 그대로이고 `#` 기호만 나타납니다. 여러 줄을 선택하면 그 안의 제목은 보통 크기의 원문으로 한 줄만 차지합니다.
마우스로 선택하면 버튼을 뗄 때 바뀌므로 끄는 동안에는 줄이 움직이지 않습니다.
더블클릭하면 처음 누른 단어가, 세 번 누르면 그 줄이 선택됩니다.
긴 제목은 창 너비에 들어가는 만큼만 커지고, 여러 줄로 넘어가는 제목은 보통 크기를 유지합니다.

## 표

커서나 선택한 글이 있는 행은 `|`와 공백까지 원문으로 보여서 보통 글처럼 고칠 수 있습니다. 나머지 행은 격자에 남습니다.
위, 아래 키는 같은 열로 움직입니다. "Show source on caret line"을 끄면 커서가 있는 행도 격자에 남습니다. 이때 왼쪽, 오른쪽 키는
셀에서 셀로 움직이고, Backspace와 Delete는 보이지 않는 `|`를 지우지 않습니다.
테두리는 문서의 줄이 아니므로 줄 번호가 없습니다. 테두리를 누르면 커서가 다음과 같이 이동합니다.

| 테두리 | 커서가 가는 곳 |
|---|---|
| 맨 위 | 머리글 행 |
| 머리글 아래 | 구분 줄 (`\|---\|`) |
| 본문 행 사이 | 아래쪽 행 |
| 맨 아래 | 표 다음 줄 |

표 다음 줄의 맨 앞에서 Backspace를 누르면 줄을 합치지 않고 마지막 행의 닫는 `|`를 지웁니다.
표는 [GitHub Flavored Markdown 규격](https://github.github.com/gfm/#tables-extension-)을 따르므로 GitHub에서 보이는 모습과 같습니다.

- 행의 맨 앞과 맨 뒤 `|`는 생략할 수 있습니다.
- 열의 수는 머리글이 정합니다. 모자란 셀은 빈 셀로 그리고, 남는 셀은 보여주지 않습니다.
- 표는 빈 줄이나 제목, 목록, 인용 같은 다른 블록이 시작될 때만 끝납니다. 표 바로 아래에 쓴 글자는 `|`가 없어도 다음 행이 됩니다.
- `|`는 인라인 코드 안에서도 셀을 나눕니다. 셀 안에 쓰려면 `\|`로 적습니다.
- 표는 인용문이나 목록 항목 안에 있을 수 있습니다. 인용문과 목록의 기호는 격자 왼쪽에 그대로 보입니다.

2000행이 넘는 표는 원문으로 둡니다.

## 다이어그램, 수식, 그림

` ```mermaid ` 코드 블록은 다이어그램으로, ` ```math ` 코드 블록과 `$$` 사이의 문단은 수식으로 보이고, 그림만 있는 줄의 그림은 그 자리에 보입니다.
누르면 원문이 나타납니다. 이때 수식과 그림은 원문 바로 아래에 계속 보이고, 수식은 입력을 따라 바뀝니다. 다이어그램은 커서가 떠나면 다시 보입니다. 모두 창 너비에 맞게 줄이며, 필요한 빈 행은 화면에만 있고 줄 번호가 없습니다.

- **다이어그램**에는 Windows 11에 들어 있는 Microsoft Edge WebView2가 필요합니다. 없거나 다이어그램 문법이 틀리면 코드가 보입니다.
  [Mermaid](https://mermaid.js.org/)는 DLL에 들어 있고, 다이어그램은 아무것도 불러오거나 스크립트를 실행할 수 없습니다.
  숨겨진 브라우저는 첫 다이어그램, 수식, SVG 그림과 함께 시작해 메모리를 약 70~140MB 쓰고, 1분 동안 새로 그린 것이 없으면 끝납니다.
  브라우저 파일은 Notepad++가 플러그인에 정해 준 폴더(`plugins\Config`)의 `NppInlineMarkdown\WebView2`에 있습니다.
- **수식**에도 WebView2가 필요합니다. GitHub도 쓰는 [MathJax](https://www.mathjax.org/)가 그리며, DLL에 들어 있습니다.
  수식은 쓴 그대로 그립니다. GitHub는 `$$` 사이의 `\{`나 줄 중간의 `\\` 같은 글을 먼저 바꾸므로, GitHub에 올릴 수식은 ` ```math ` 코드 블록이 안전합니다.
  링크와 HTML을 넣는 명령은 쓸 수 없고, `\newcommand`는 그 수식 안에서만 통합니다. 문법이 틀린 수식은 쓴 그대로 보입니다.
- **그림**은 저장된 문서를 기준으로 한 상대 주소의 파일이어야 합니다. PNG, JPEG, GIF(첫 장면만), BMP처럼 Windows가 읽을 수 있는 형식과
  SVG를 지원하며, SVG에는 WebView2가 필요합니다. GitHub처럼 한 문단의 여러 그림은 나란히 보입니다.
- **웹 그림**은 **플러그인 > Markdown Inline > Load web images**를 켜지 않으면 불러오지 않으므로, 문서를 열어도 어떤 서버에도 접속하지 않습니다.
  켜면 그림이 있는 서버가 내 IP 주소와 문서를 연 시각을 알 수 있습니다. `https` 주소만 쿠키 없이 하나에 10MB까지 불러옵니다.
  Notepad++를 다시 시작하면 꺼집니다.

## 체크박스와 링크

체크박스를 누르면 `[ ]`와 `[x]`가 서로 바뀝니다. 커서는 움직이지 않고, 실행 취소로 되돌릴 수 있습니다.
커서가 바로 옆에 있는 체크박스는 원문으로 보이므로 누를 수 없습니다.

링크나 그림을 더블클릭하면 주소가 열립니다. 한 번 누르면 커서만 옮겨집니다.

| 주소 | 동작 |
|---|---|
| `https://...`, `http://...`, `mailto:...` | 브라우저나 메일 프로그램으로 엽니다 |
| `docs/a.md` (문서 기준 상대 주소) | Notepad++로 엽니다. 폴더는 탐색기로, 그림과 PDF는 정해진 프로그램으로 엽니다 |
| `#이름`, `docs/a.md#이름` | GitHub가 그 이름을 붙이는 제목으로 이동합니다 |
| 각주 번호 | 각주 내용으로 이동하고, 그곳에서는 처음 나온 본문 위치로 돌아갑니다 |
| 그 밖의 `file:`, `C:\...`, `/...`, `\\server\...` 등 | 안전을 위해 열지 않고 상태 표시줄에 알립니다 |

프로그램은 절대 실행하지 않습니다. 링크 안의 단어를 선택하려면 한 번 누른 뒤 키보드를 쓰거나 끌어서 선택하세요.

## 접기

제목 옆 접기 여백의 버튼을 누르거나 Notepad++의 **보기** 메뉴(**모두 접기** 등)를 씁니다.
제목을 접으면 같은 단계나 더 높은 단계의 다음 제목 바로 앞까지 숨습니다. 따라서 `#`을 접으면 그 아래의 `##`와 `###`도 함께 접힙니다.
밑줄형 제목은 첫 줄에 버튼이 있습니다.

저장하거나 탭을 바꿔도 접힌 상태가 유지되지만, Notepad++를 다시 시작하면 모두 펼쳐집니다.

## 설치

1. Notepad++를 닫습니다.
2. 쓰는 Notepad++에 맞는 zip을 고릅니다. 64비트는 `x64`, 32비트는 `x86`, ARM 64비트는 `arm64`입니다. **? > Notepad++ 정보**에서 확인할 수 있습니다.
3. 그 안의 `NppInlineMarkdown.dll`을 `<Notepad++>\plugins\NppInlineMarkdown\NppInlineMarkdown.dll`로 복사합니다.
4. Notepad++를 시작하고 마크다운 파일을 엽니다.

**플러그인 > Markdown Inline** 메뉴에서 다음을 켜고 끕니다.

- **Render Markdown inline**: 끄면 플러그인은 아무 일도 하지 않습니다. Notepad++의 원래 언어 강조를 포함해
  플러그인이 없을 때와 똑같이 보입니다.
- **Show source on caret line**: 커서가 안에 있거나 바로 옆에 있는 것의 기호를 표시합니다(글자 모양은 유지).
- **Load web images**: [다이어그램, 수식, 그림](#다이어그램-수식-그림) 참고. 시작할 때마다 꺼져 있습니다.

같은 메뉴의 **Custom...** 은 기호와 색을 고르는 창을 엽니다.

64비트 Notepad++ 8.9.8.1과 32비트 Notepad++ 8.9.9.1에서 테스트했습니다. ARM64 빌드는 아직 테스트하지 않았습니다.

## 사용자 설정

**플러그인 > Markdown Inline > Custom...** 에서 요소별 기호, 글자 색, 배경과 제목의 글자 크기를 바꿉니다.
고른 값은 DLL 옆 `rendercustom.json`의 `custom` 부분에 바로 저장되고 편집창에 나타납니다.
사용자 설정이 있는 항목에는 `*`가 붙습니다.

기본 기호는 어느 글꼴에서나 제대로 보이도록 ASCII만 씁니다. 체크박스는 플러그인이 직접 그립니다(창에서는 **상자**).
창에는 ASCII 기호가 먼저 나오고, 그다음에 현재 편집창 글꼴에 있는 유니코드 기호만 나옵니다.
다른 글자도 한 글자라면 직접 입력할 수 있지만, 다른 글꼴로 그려지거나 빈 네모로 보일 수 있습니다.

- **이 항목 초기화**: 그 항목을 `custom`에서 지웁니다.
- **JSON에서 수정**: 항목의 현재 값을 `custom`에 쓰고 파일의 그 줄을 엽니다.

창의 문구는 Windows 표시 언어가 한국어이면 한국어로, 그 밖에는 영어로 나옵니다.

```json
{
  "custom": {
    "link": { "color": "blue", "glyph": "→" }
  }
}
```

`custom`은 `elements`보다 우선합니다. 창은 `custom` 부분만 다시 씁니다.
DLL이 있는 폴더에 쓰기 권한이 있어야 합니다.

### 파일을 직접 고치기

모양과 색의 기본값은 DLL에 내장된 [src/settings/rendercustom.json](src/settings/rendercustom.json)에서 옵니다.
바꾸려면 `NppInlineMarkdown.dll` 옆에 `rendercustom.json`을 두고 바꿀 항목만 적습니다.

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

## 빌드

CMake 3.20 이상과 C++ 워크로드가 설치된 Visual Studio가 필요합니다. WebView2 SDK는 처음 구성할 때 내려받습니다.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

32비트와 ARM64 Notepad++용은 각각 다른 폴더에 빌드합니다. ARM64에는 Visual Studio의 "MSVC Build Tools for ARM64/ARM64EC"가 필요합니다.

```powershell
cmake -S . -B build-x86 -A Win32
cmake --build build-x86 --config Release
cmake -S . -B build-arm64 -A ARM64
cmake --build build-arm64 --config Release
```

배포할 파일을 만들려면 변경을 모두 커밋한 뒤 폴더마다 실행합니다.

```powershell
cmake --build build --config Release --target release
cmake --build build-x86 --config Release --target release
cmake --build build-arm64 --config Release --target release
```

`dist`에 네 파일이 생기며, 반드시 함께 배포해야 합니다.

- `NppInlineMarkdown-<버전>-x64.zip`, `-x86.zip`, `-arm64.zip`: DLL과 `LICENSE`, `THIRD_PARTY_NOTICES.md`, MathJax의 라이선스
- `NppInlineMarkdown-<버전>-source.zip`: GPL이 요구하는 같은 버전의 소스 코드

### 소스 구조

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

### 동작 규정과 테스트

플러그인이 지켜야 하는 동작은 [docs/BEHAVIOR.ko.md](docs/BEHAVIOR.ko.md)에 번호로 정리되어 있고, 규정마다 같은 번호의
[GoogleTest](https://github.com/google/googletest) 테스트가 있습니다. 동작을 고치면 영어판과 한국어판의 규정, 테스트를 함께 고칩니다.

```powershell
pwsh test/run_tests.ps1 -NppExe "C:/Program Files/Notepad++/notepad++.exe"
pwsh test/run_tests.ps1 -Arch x86 -NppExe "<32비트 Notepad++ 폴더>/notepad++.exe"
pwsh test/run_tests.ps1 -Arch arm64 -NppExe "<ARM64 Notepad++ 폴더>/notepad++.exe"
```

ARM64가 아닌 PC에서 `-Arch arm64`는 빌드만 합니다.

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

## 감사의 말

[render-markdown.nvim](https://github.com/MeanderingProgrammer/render-markdown.nvim)
(MIT, Copyright (c) 2024 Vlad)에서 영감을 받았습니다. 독립된 프로젝트이며 원작자나 Notepad++ 프로젝트와
관계가 없고 그들의 보증을 받지 않았습니다.

## 라이선스

Copyright (C) 2026 sungmen (spe0678@gmail.com)

GPL-3.0-or-later. [LICENSE](LICENSE)를 참고하세요.

### 사용 중인 라이브러리

| 라이브러리 | 쓰는 곳 | 저작권 | 라이선스 | DLL에 포함 |
|---|---|---|---|---|
| [Scintilla](https://www.scintilla.org/) | 편집기 연결(헤더 파일) | Copyright 1998-2021 Neil Hodgson | [Scintilla](THIRD_PARTY_NOTICES.md#scintilla) (HPND) | 예 |
| [Notepad++](https://github.com/notepad-plus-plus/notepad-plus-plus) | Notepad++ 연결(헤더 파일) | Copyright (C) 2024 Don HO | GPL-3.0-or-later | 예 |
| [Mermaid](https://github.com/mermaid-js/mermaid) 13.0.0 | 다이어그램 그리기 | Copyright (c) 2014 - 2026 Knut Sveidqvist | [MIT](third_party/mermaid/LICENSE) | 예 |
| [MathJax](https://github.com/mathjax/MathJax) 3.2.2 | 수식 그리기 | Copyright (c) The MathJax Consortium | [Apache-2.0](third_party/mathjax/LICENSE) | 예 |
| [Microsoft Edge WebView2 SDK](https://www.nuget.org/packages/Microsoft.Web.WebView2) 1.0.4443.33 | 이것들을 그리는 브라우저 시작 | Copyright (C) Microsoft Corporation | [BSD-3-Clause](THIRD_PARTY_NOTICES.md#microsoft-edge-webview2-sdk) | 예 |
| [GoogleTest](https://github.com/google/googletest) 1.17.0 | 테스트 | Copyright 2008, Google Inc. | BSD-3-Clause | 아니요, 테스트용 |
| [CommonMark Spec](https://spec.commonmark.org/0.31.2/) 0.31.2 | 테스트의 예제 | Copyright (C) 2014-16 John MacFarlane | [CC-BY-SA-4.0](THIRD_PARTY_NOTICES.md#commonmark-spec) | 아니요, 테스트용 |

라이선스 전문은 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)와 위에 연결한 `LICENSE` 파일에 있습니다.
Mermaid와 MathJax 파일은 고치지 않았으며, 그 안에는 다른 프로젝트의 다음 코드가 들어 있습니다.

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

Direct2D, DirectWrite, WIC, WinHTTP처럼 Windows에 들어 있는 기능은 함께 배포하지 않습니다.
