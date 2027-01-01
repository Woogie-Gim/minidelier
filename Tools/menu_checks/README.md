# 메뉴 점검

실제 클릭과 키 입력을 보내 메뉴를 확인하는 순서 파일. 개발용 빌드에서만 동작

```
UnrealEditor.exe Minidelier.uproject -game -windowed -ForceRes -ResX=1920 -ResY=1080 -saveddirsuffix=이름 -MdlScript=Tools/menu_checks/new_game.txt
```

- `-saveddirsuffix`를 꼭 붙임. `Saved_이름` 폴더를 써서 실제 저장과 설정을 건드리지 않음
- 결과는 로그의 `LogMdl 확인 …: 통과/실패`, 화면은 `Saved_이름/AutoRun/`
- `expect`는 상태 글에 그 문자열이 있는지 봄. 상태 값은 `AMdlGameMode::DescribeState`

| 파일 | 내용 | 시작 조건 |
|---|---|---|
| `new_game.txt` | 메인 화면, 설정, 새 게임, 첫 게임 방법, 멈춤, 강화 | `SaveGames/Minidelier.sav` 하나 |
| `save_slots.txt` | 수동 저장, 복사본, 덮어쓰기, 삭제, 취소 | `SaveGames/Minidelier.sav` 하나 |
| `settings_kill.txt` | 설정을 바꾸고 기다림. 밖에서 강제로 끝냄 | 없음 |
| `broken.txt` | 깨진 저장과 칸 바꾸기, 설정 유지 | 1번은 본 파일만 깨짐, 2번은 정상, 3번은 모두 깨짐, 위 실행의 `MdlSettings.sav` |
| `video.txt` | 창과 전체 화면, 해상도 | 없음 |
| `empty.txt` | 저장이 없을 때의 이어하기 | 없음 |
| `slots_shot.txt` | 저장 칸 캡처 | 저장이 든 칸 |
| `plates.txt` | 5스테이지 표지판 뒤집기, 안내, 트레이 거절 | 없음 |
| `pairs.txt` | 4스테이지 짝 부품 | 없음 |
| `glass.txt` | 6스테이지 금 간 유리 | 없음 |
| `mixed.txt` | 7스테이지 유리, 표지판, 짝 | 없음 |
| `bonus.txt` | 완성 보너스, 다시 불러오기, 진열장의 감상 | 없음. `-MdlLeft=1`을 함께 붙임 |
| `gallery.txt` | 메인 화면의 감상 | 없음 |

- 저장이 없어야 하는 것은 실행마다 새 `-saveddirsuffix`를 씀. 앞 실행의 저장이 남으면 덮어쓰기 확인 창에서 멈춤
- `part`, `drawer`, `tray`는 작업대를 실제로 클릭. `press`, `move`, `release`는 화면 비율 좌표
- `seen=1`은 손에 든 부품이 더미에 가리지 않는다는 뜻
