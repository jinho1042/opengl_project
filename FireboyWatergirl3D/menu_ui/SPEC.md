# 메뉴 화면 에셋 + 구현 설계서 (VS Code AI에게 전달용)

FireboyWatergirl3D(C++, OpenGL 3.3 Core, GLFW, GLEW, GLM, Visual Studio Debug|x64)에
**시작 화면, 스테이지 선택, 일시정지 메뉴, 종료 확인, 게임오버** 화면을 추가하기 위한 이미지와 설계입니다.
`mockups/` 폴더의 그림이 완성된 모습이고, 아래 좌표는 모두 **1920×1080 기준 화면**의 왼쪽 위 좌표(px)입니다.

---

## 0. AI에게 줄 요청문 예시 (그대로 복사해서 쓰세요)

> 이 SPEC.md와 mockups/ 그림대로 게임에 메뉴 화면을 추가해 줘. 바로 구현하지 말고 먼저 코드를 읽고 계획을 설명한 뒤 내 승인을 받아.
> 지켜야 할 것:
> - 소스는 UTF-8(BOM 포함) + CRLF 유지
> - 새 파일은 먼저 물어보고, 추가하면 .vcxproj와 .vcxproj.filters에 등록
> - 주석은 한국어로 짧게
> - 기존 플레이(이동, 충돌, 레버/스위치, 화면 분할, 카메라)는 그대로 동작해야 함
> - 다 하면 Debug|x64로 빌드해서 에러가 없는지 확인하고, 확인 못 한 부분은 알려 줘

---

## 1. 파일 구성

```
assets/
  ui/
    bg_menu.png              메뉴 배경 (1920x1080, 이미 어둡게 + 흐리게 처리됨)
    bg_scene_raw.png         배경 원본 (목업용, 게임에서는 안 써도 됨)
    title.png                게임 제목 "FIREBOY & WATERGIRL 3D"
    controls_panel.png       시작 화면 아래 키 설명 패널
    panel_pause.png          일시정지 패널
    panel_confirm.png        종료 확인 패널
    panel_gameover.png       게임오버 패널
    hint_start.png / hint_menu.png / hint_stage.png / hint_confirm.png / hint_gameover.png   화면 아래 조작 안내 줄
    labels/<이름>_normal.png / <이름>_selected.png    메뉴 항목 (평소: 흰 돌색 "GAME START" / 선택: 금색 "- GAME START -")
        game_start, exit_game, resume, restart, stage_select, main_menu, yes, no, back,
        retry, next_stage   ← retry/next_stage는 나중 게임오버/클리어 화면용
    labels/<이름>_header.png  화면 제목: select_stage, paused, quit_title, stage_clear (금색), game_over (빨간색)
    labels/reason_*.png       게임오버 원인: reason_fireboy_water, reason_watergirl_lava,
                              reason_fireboy_poison, reason_watergirl_poison, reason_wrong_liquid(원인을 모를 때)
    labels/quit_message.png   "ARE YOU SURE YOU WANT TO QUIT?"
    stages/stage_<n>_normal.png / stage_<n>_selected.png  (n = 1~5, 글자만 있는 카드. 선택 시 금색 "- n -"), stages/stage_locked.png
  fonts/
    font_gold.png + font_gold.fnt     금색 비트맵 폰트 (BMFont 텍스트 형식, 64px)
    font_white.png + font_white.fnt   흰색 + 외곽선 폰트 (셰이더에서 색을 곱해 쓰기, 48px)
    OFL_Cardo.txt                     원본 글꼴(Cardo, SIL OFL) 라이선스 — 함께 배포
mockups/       완성 예상 그림 4장
layout.json    아래 표와 같은 내용 (요소별 파일과 좌표)
tools/         이미지를 다시 만드는 Python 스크립트 (numpy, Pillow)
```

모든 PNG는 RGBA(투명 배경)입니다. **알파 블렌딩을 켜고** 그려야 합니다.
`assets` 폴더는 프로젝트 폴더(= Visual Studio 디버깅 작업 디렉터리, 기본값 `$(ProjectDir)`)에 두면
`"assets/ui/title.png"` 같은 상대 경로로 열 수 있습니다.

## 2. 글자 그리기 방식 비교와 추천

| 방법 | 장점 | 단점 |
|---|---|---|
| **A. 글자를 미리 그린 PNG** (labels/*.png) | 가장 예쁘고(그라데이션, 외곽선, 빛) 코드가 쉬움: 사각형 하나에 텍스처 하나 | 문구를 바꾸려면 이미지를 다시 만들어야 함 |
| B. 비트맵 폰트 아틀라스 (fonts/*.fnt) | 아무 문자열이나 그릴 수 있음 (점수, 시간, 스테이지 이름) | .fnt 파싱과 글자별 사각형 코드가 필요 |
| C. 코드 안 도트 폰트를 큐브로 | 외부 파일 없음 | 참고 이미지 같은 느낌을 낼 수 없음 |

**추천: 메뉴 문구는 A, 바뀌는 글자(나중에 점수나 시간)가 생기면 B.**
B를 쓸 때: `.fnt`의 `char id=… x y width height xoffset yoffset xadvance` 값으로
글자마다 `(펜x + xoffset, 펜y + yoffset)` 위치에 `width×height` 사각형을 그리고, UV는 아틀라스의 `(x, y, width, height)`.
그 다음 `펜x += xadvance`. 줄 높이는 `common lineHeight`.

## 3. 이미지 로딩
OpenGL에는 PNG 로더가 없으므로 **stb_image.h**(공개 단일 헤더, 퍼블릭 도메인) 추가가 필요합니다 → **새 파일이니 사용자 승인 필요.**
- `stbi_set_flip_vertically_on_load(true)`로 불러오거나, UV의 v를 뒤집어서 쓰기
- 형식은 `GL_RGBA`, 필터는 `GL_LINEAR`, 랩은 `GL_CLAMP_TO_EDGE` (가장자리 번짐 방지)
- 투명 PNG는 `glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA)`

## 4. 화면에 2D로 그리는 법
- **가상 해상도 1920×1080**으로 좌표를 잡고, 창 크기에 맞게 **비율을 유지한 채 확대/축소**(남는 부분은 검은 띠)
  - `scale = min(winW/1920, winH/1080)`, `offsetX = (winW - 1920*scale)/2`, `offsetY = (winH - 1080*scale)/2`
- 직교 투영 `glm::ortho(0, 1920, 1080, 0)` (y가 아래로 커지게 하면 표의 좌표를 그대로 쓸 수 있음)
- UI 전용 셰이더 1쌍(텍스처 × 색상 × 알파) + 사각형 VAO 1개를 만들어 모든 이미지에 재사용
- UI를 그릴 때는 `glDisable(GL_DEPTH_TEST)`, 블렌딩 켜기, 다 그린 뒤 원래대로 돌려놓기
- **화면 분할과의 관계:** 게임 장면은 지금처럼 좌우 뷰포트 2개로 그리고, 일시정지 UI는 그 다음에 `glViewport(0,0,winW,winH)`로 **창 전체에 한 번** 그림

## 5. 상태 관리 설계

```cpp
enum class GameState {
    Title,        // 시작 화면: GAME START / EXIT GAME + 키 설명
    StageSelect,  // 스테이지 카드 선택
    Playing,      // 게임 플레이 (기존 코드)
    Paused,       // 일시정지 메뉴 (게임 화면 위에 덮어 그림)
    QuitConfirm,  // 정말 종료? 예/아니오
    GameOver,     // 게임오버: 원인 문구 + RETRY / STAGE SELECT / MAIN MENU
    // 나중에 추가: StageClear (stage_clear_header.png, next_stage 라벨 준비돼 있음)
};
```
- 매 프레임 `switch (state)`로 **입력 처리 함수**와 **그리기 함수**를 상태마다 따로 호출
  (예: `updateTitle()/drawTitle()`, `updatePaused()/drawPaused()` …). 새 화면은 enum 하나와 함수 2개만 추가하면 됨
- **QuitConfirm은 어디서 왔는지 기억**(`prevState`)해서 "아니오"나 ESC면 그 화면으로 돌아가기
- **Paused 동안은 캐릭터 이동과 level.update()를 하지 않고** 화면만 그대로 그림 (게임이 멈춘 것처럼 보임)

### 화면 이동 규칙
| 현재 | 입력 | 다음 |
|---|---|---|
| Title | GAME START 결정 | StageSelect |
| Title | EXIT GAME 결정 / ESC | QuitConfirm |
| StageSelect | 카드 결정 | 해당 스테이지 로드 → Playing |
| StageSelect | ESC | Title |
| Playing | ESC | Paused |
| Paused | RESUME / ESC | Playing |
| Paused | RESTART | 같은 스테이지 다시 로드 → Playing |
| Paused | STAGE SELECT | StageSelect |
| Paused | MAIN MENU | Title |
| Playing | 캐릭터가 맞지 않는 액체(또는 독)에 닿음 | GameOver (원인 저장) |
| GameOver | RETRY / R 키 | 같은 스테이지 다시 로드 → Playing |
| GameOver | STAGE SELECT | StageSelect |
| GameOver | MAIN MENU / ESC | Title |
| QuitConfirm | YES | `glfwSetWindowShouldClose(window, true)` |
| QuitConfirm | NO / ESC | 이전 화면 |

### 메뉴 입력
- 위/아래(또는 W/S)로 선택 이동, Enter로 결정, ESC는 위 표대로. 스테이지 카드와 예/아니오는 **왼쪽/오른쪽(또는 A/D)**도 받기
- **키를 꾹 눌러도 한 번만 반응:** 키마다 직전 프레임 상태를 저장해 두고 `지금 눌림 && 직전엔 안 눌림`일 때만 처리
  (지금 점프에 쓰는 방식과 같음). 상태가 바뀌는 프레임에도 이 기록을 갱신해야 다음 화면에서 Enter가 연달아 먹히지 않음
- **마우스:** 커서 위치를 위 4번의 `scale/offset`으로 1920×1080 좌표로 바꾼 뒤, 아래 표의 사각형(x, y, w, h) 안에 있으면 그 항목을 선택 상태로, 왼쪽 버튼을 **누르는 순간**에 결정
- 선택된 항목은 `_selected.png`("- GAME START -"처럼 양옆에 줄표가 붙은 금색 글자), 나머지는 `_normal.png`를 그림. 별도 커서는 없음
- 선택/평소 이미지는 폭이 다르므로 항상 **가로 중심 기준**으로 배치 (x = 중심 − w/2, y = 세로중심 − h/2)
- 종료 확인의 기본 선택은 **NO** (실수로 꺼지지 않게)

## 6. 스테이지 구조 (늘어날 것을 대비)
```cpp
struct StageInfo { const char* name; void (*build)(Level&); };
const StageInfo STAGES[] = { { "STAGE 1", buildTestLevel } /* , { "STAGE 2", buildStage2 } … */ };
```
- `loadStage(i)`: Level을 **완전히 비운 뒤** `STAGES[i].build(level)` → 캐릭터 두 명을 시작 위치로, 속도 0, 점프 상태 초기화 → 카메라 초기화
- RESTART도 `loadStage(currentStage)`를 다시 부르면 됨 (상자, 발판, 레버, 스위치가 모두 처음으로 돌아감)
- 카드 이미지는 1~5번이 준비돼 있음. 아직 없는 스테이지(배열 길이 이상)는 `stage_locked.png`로 그리고 선택은 되지만 결정은 막기

## 7. 화면별 배치 (1920×1080 기준)
선택/평소 이미지는 크기가 조금 다를 수 있으니 **가로 가운데 정렬**(x = 중심 − w/2)로 계산하는 게 안전합니다.
메뉴 항목의 중심 좌표(x, y) (게임오버 포함 전체 값은 아래 표 참고): 시작 화면 (960, 428), (960, 522) / 일시정지 (960, 454), (960, 550), (960, 644), (960, 740) / 종료 확인 (720, 634), (1200, 634).

### 게임오버 원인 고르기
- 게임오버가 되는 순간 `누가(Fireboy/Watergirl)`, `무엇에(물/용암/독)` 빠졌는지 저장해 두고 그에 맞는 `reason_*.png`를 그림
- GameOver 동안에는 Paused처럼 이동과 level.update()를 멈추고 마지막 장면을 그대로 그린 뒤 어둡게 덮음

### 시작 화면 (`start`)
- 배경: `ui/bg_menu.png`

| 역할 | 파일 | x | y | w | h |
|---|---|---|---|---|---|
| title | `ui/title.png` | 156 | 30 | 1607 | 308 |
| menu item 0 | `ui/labels/game_start_selected.png` | 670 | 374 | 580 | 108 |
| menu item 1 | `ui/labels/exit_game_normal.png` | 757 | 488 | 406 | 69 |
| key guide (static) | `ui/controls_panel.png` | 288 | 654 | 1344 | 402 |

### 스테이지 선택 (`stage_select`)
- 배경: `ui/bg_menu.png`

| 역할 | 파일 | x | y | w | h |
|---|---|---|---|---|---|
| header | `ui/labels/select_stage_header.png` | 523 | 90 | 874 | 171 |
| stage card 0 | `ui/stages/stage_1_selected.png` | 152 | 400 | 304 | 274 |
| stage card 1 | `ui/stages/stage_2_normal.png` | 480 | 400 | 304 | 274 |
| stage card 2 | `ui/stages/stage_3_normal.png` | 808 | 400 | 304 | 274 |
| stage card 3 | `ui/stages/stage_4_normal.png` | 1136 | 400 | 304 | 274 |
| stage card 4 | `ui/stages/stage_5_normal.png` | 1464 | 400 | 304 | 274 |
| hint bar | `ui/hint_stage.png` | 511 | 960 | 898 | 66 |

### 일시정지 (`pause`)
- 배경: `ui/bg_scene_raw.png`, 그 위에 검은 사각형 알파 0.55
- 메모: background = the game scene drawn normally this frame (not updated), then a fullscreen black quad with alpha 0.55

| 역할 | 파일 | x | y | w | h |
|---|---|---|---|---|---|
| panel | `ui/panel_pause.png` | 460 | 200 | 1000 | 640 |
| header | `ui/labels/paused_header.png` | 704 | 240 | 511 | 171 |
| menu item 0 | `ui/labels/resume_selected.png` | 747 | 401 | 425 | 107 |
| menu item 1 | `ui/labels/restart_normal.png` | 800 | 515 | 319 | 69 |
| menu item 2 | `ui/labels/stage_select_normal.png` | 708 | 610 | 503 | 69 |
| menu item 3 | `ui/labels/main_menu_normal.png` | 740 | 706 | 440 | 68 |
| hint bar | `ui/hint_menu.png` | 474 | 960 | 971 | 66 |

### 종료 확인 (`quit_confirm`)
- 배경: `ui/bg_menu.png`, 그 위에 검은 사각형 알파 0.5
- 메모: default selection is NO (safer). Draw the start screen underneath, then the overlay.

| 역할 | 파일 | x | y | w | h |
|---|---|---|---|---|---|
| panel | `ui/panel_confirm.png` | 410 | 290 | 1100 | 470 |
| header | `ui/labels/quit_title_header.png` | 576 | 325 | 768 | 190 |
| message | `ui/labels/quit_message.png` | 509 | 485 | 901 | 58 |
| horizontal item 0 | `ui/labels/yes_normal.png` | 648 | 600 | 144 | 69 |
| horizontal item 1 | `ui/labels/no_selected.png` | 1070 | 581 | 260 | 107 |
| hint bar | `ui/hint_confirm.png` | 449 | 960 | 1021 | 66 |

### 게임오버 (`game_over`)
- 배경: `ui/bg_scene_raw.png`, 그 위에 검은 사각형 알파 0.6, 그 위에 빨간 사각형 RGBA (90, 0, 0, 60)
- 메모: background = the game scene drawn normally (characters stopped), then black alpha 0.6 and a red quad (90,0,0) alpha 60/255. R works as a shortcut for RETRY.

| 역할 | 파일 | x | y | w | h |
|---|---|---|---|---|---|
| panel | `ui/panel_gameover.png` | 460 | 180 | 1000 | 660 |
| header | `ui/labels/game_over_header.png` | 484 | 210 | 951 | 212 |
| reason (one of labels/reason_*.png) | `ui/labels/reason_fireboy_water.png` | 553 | 395 | 813 | 52 |
| menu item 0 | `ui/labels/retry_selected.png` | 770 | 491 | 380 | 107 |
| menu item 1 | `ui/labels/stage_select_normal.png` | 708 | 605 | 503 | 69 |
| menu item 2 | `ui/labels/main_menu_normal.png` | 740 | 701 | 440 | 68 |
| hint bar | `ui/hint_gameover.png` | 472 | 960 | 976 | 66 |
