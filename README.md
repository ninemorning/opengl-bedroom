# OpenGL Snow Cabin — 겨울 마을 크리스마스 전시관

한양대학교 ERICA 컴퓨터그래픽스 팀ONE 프로젝트

OpenGL로 눈 내리는 겨울 마을과 크리스마스 통나무 오두막을 렌더링한 **인터랙티브 3D 가상 전시**입니다. 관람객은 1인칭 시점으로 마을 입구에서 출발해 거리를 걸어 오두막 안팎을 둘러보며, 전시품 가까이에서 **Q** 키를 눌러 각 전시품과 사용된 그래픽스 기술에 대한 설명 카드를 볼 수 있습니다.

## 주요 기능

### 전시
- 전시품 설명 카드: 전시품에 다가가 바라보면 안내 문구가 뜨고, Q 키로 설명 카드를 열고 닫음 (화면 공간 UI, 알파 블렌딩, 페이드 애니메이션)
- 전시품 11곳: 전시 입구, 오두막 외관, 벽난로, 화환, 털 러그, 괘종시계, 창문과 날씨, 크리스마스 트리, 침실, 서재, 뒤뜰

### 렌더링
- 다중 점광원 조명 (샹들리에, 스탠드, 벽난로 불빛) + 톤 매핑
- 그림자: 샹들리에와 벽난로 불빛에 대한 전방향 섀도 매핑 (큐브맵 + 지오메트리 셰이더로 6면 동시 렌더링, PCF 소프트 섀도)
- 벽난로 불꽃: 노이즈 기반 프래그먼트 셰이더 + 가산 혼합, 불씨 파티클
- 털 러그: Shell Texturing (24층 쉘 + 절차적 털 높이 텍스처 + 알파 컷오프)
- 알파 테스트: 화환 솔잎, 시계 유리 등 투명 텍스처 처리
- 투명 유리 창문 (블렌딩) 과 은은한 반사광
- 하늘 셰이더: 별밤 / 노을의 그라디언트 하늘, 달, 반짝이는 별 파티클
- 눈 / 비 파티클: 위치를 버텍스 셰이더에서 실시간 계산, 실내에는 내리지 않음
- 오두막 외관: 두께 있는 외벽, 35° 박공지붕과 눈 쌓인 지붕, 돌 굴뚝 (Z-fighting 해결)
- 마을: 집, 가로등, 강, 다리, 산, 크리스마스 트리

### 모델
- OBJ / MTL 모델 로더 (`src/Model.h`): 재질별 메시 분리, 텍스처 캐시, RGBA 텍스처 지원
- Poly Haven 고해상도 모델 20여 종 (침대, 소파, 책상, 샹들리에, 벽등, 가로등, 괘종시계 등)
- 괘종시계: 시침 / 분침을 분리해 실제 시간에 맞춰 회전
- 크리스마스 트리 (약 23만 삼각형, 15개 재질), 화환 (84만 → 15만 폴리곤으로 간소화)

### 상호작용
- 1인칭 카메라, 달리기 (시야각 확대 + 걸음 흔들림)
- AABB 충돌 감지 (가구, 벽, 집, 가로등, 산, 강)
- 날씨 5종 전환 (눈 / 비 / 맑음 / 별밤 / 노을), 눈·비 강도 조절 (입자 수, 크기, 속도, 바람)
- 벽난로에 장작 넣기: 불 크기와 조명이 커지고 시간이 지나면 약해짐
- E 키 하나로 문과 조명 조작, F 키 하나로 침대에 눕기 / 소파·안락의자·뒤뜰 벤치에 앉기

## 조작 방법

| 키 | 기능 |
|---|---|
| W / A / S / D | 이동 |
| 마우스 | 시점 회전 |
| Shift (누른 채 이동) | 달리기 |
| Q | 전시품 설명 카드 열기 / 닫기 |
| E | 문 열기 / 닫기 (문 근처), 스탠드 On / Off (책상 근처), 천장 조명 On / Off (그 외 실내) |
| F | 침대에 눕기, 소파 / 안락의자 / 벤치에 앉기 · 다시 누르면 일어나기 |
| G | 벽난로에 장작 넣기 (벽난로 근처) |
| 1 / 2 / 3 / 4 / 5 | 눈 / 비 / 맑음 / 별밤 / 노을 |
| ↑ / ↓ | 눈 / 비 강도 조절 |
| ESC | 종료 |

창 제목 표시줄에 현재 눈 / 비 강도와 벽난로 불 세기가 표시됩니다.

> 한글 / 중국어 입력기가 켜져 있으면 키 입력이 안 될 수 있습니다. 실행 후 영문 입력 상태로 바꿔 주세요.

## 개발 환경

- Windows, Visual Studio 2022 이상 (x64)
- OpenGL 3.3 Core
- GLFW, GLAD, GLM, stb_image (모두 저장소에 포함)

## 빌드 및 실행

1. 저장소를 클론합니다.
2. `opengl-bedroom/opengl-bedroom.slnx` 를 Visual Studio로 엽니다.
3. 상단 구성을 **Debug / x64** 로 선택합니다.
4. F5로 실행합니다.

라이브러리 경로는 `$(ProjectDir)` 기준 상대 경로로 설정되어 있어 별도 설정 없이 빌드됩니다.
셰이더, 텍스처, 모델은 프로젝트 폴더 기준 상대 경로로 불러오므로 Visual Studio에서 실행해야 합니다.
화환 모델이 커서 처음 실행할 때 로딩에 몇 초 걸릴 수 있습니다.

## 폴더 구조

```
opengl-bedroom/
├─ src/       main.cpp, Shader.h, Camera.h, Model.h, glad.c
├─ shaders/   basic, flame, snow, rain, spark, sky, star, ui, shadow (.vert / .geom / .frag)
├─ assets/
│  ├─ textures/                바닥 / 벽 / 돌 텍스처
│  ├─ ui/                      전시품 설명 카드, 안내 문구 이미지
│  └─ models/
│     ├─ furniture_hd/         Poly Haven 등 고해상도 모델
│     ├─ christmas_tree/       크리스마스 트리
│     └─ furniture/            Kenney 가구 (초기 버전)
├─ include/   GLFW, glad, KHR, glm, stb_image.h
└─ lib/       glfw3.lib
```

## 에셋 출처

- 바닥 / 벽 / 돌 텍스처: [Poly Haven](https://polyhaven.com) (CC0)
- 가구 및 소품 모델: [Poly Haven](https://polyhaven.com) (CC0)
  - GothicBed_01, sofa_03, gothic_coffee_table, wooden_table_02, round_wooden_table_02, vintage_cabinet_01, modern_arm_chair_01
  - Chandelier_01, industrial_wall_sconce, industrial_pipe_lamp, street_lamp_01, large_iron_gate, modular_street_seating
  - vintage_grandfather_clock_01, alarm_clock_01, fancy_picture_frame_01, Ukulele_01, chess_set, gamepad, classic_laptop, book_encyclopedia_set_01
- 크리스마스 화환: "Christmas Wreath With Bells", 제작자: ShaunBr, CGTrader (무료 모델)
- 크리스마스 트리 모델: "Christmas tree stylized low-poly free", 제작자: [ogilko], CGTrader, 라이선스: CGTrader Royalty Free License (no AI)
- 초기 가구 모델: [Kenney Furniture Kit](https://kenney.nl) (CC0)
