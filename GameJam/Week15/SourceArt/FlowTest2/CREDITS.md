# FlowTest2 텍스처·소품 출처

모두 Poly Haven(https://polyhaven.com)의 CC0(퍼블릭 도메인) 텍스처입니다. 출처 표기 의무는 없지만 기록해 둡니다.

## 지금 맵이 쓰는 것 (2026-12-05 두 번째 버전, 넓은 탈출 맵)

원본 2K(일부 1K) JPG를 받아 어둡게·채도 낮게 바꾸고 핏자국을 더한 뒤 BC7로 압축해 엔진 텍스처(.masset)로 넣었습니다.
색 텍스처는 2048px(바닥·타일·셔터·벽) 또는 1024px, 노멀 맵은 1024px입니다. 이 폴더의 JPG는 받은 원본을 1024px로 줄인 사본입니다.

| 엔진 에셋 | 원본 | 작가 | 링크 |
|---|---|---|---|
| T_FT2_Floor(+_N) | Damaged Concrete Floor | Rob Tuytel | https://polyhaven.com/a/damaged_concrete_floor |
| T_FT2_Tiles(+_N) | Dirty Tiles | Matterfield, Jenelle van Heerden | https://polyhaven.com/a/dirty_tiles |
| T_FT2_Shutter(+_N) | Rusted Shutter | Dimitrios Savva | https://polyhaven.com/a/rusted_shutter |
| T_FT2_WallBlood(+_N), T_FT2_ScrawlRun·ScrawlBelow 바탕 | Concrete Wall 006 | Dario Barresi, Charlotte Baglioni | https://polyhaven.com/a/concrete_wall_006 |
| T_FT2_Grate(+_N) | Metal Grate Rusty | Rob Tuytel, Dimitrios Savva | https://polyhaven.com/a/metal_grate_rusty |
| T_FT2_PitDebris | Concrete Debris | Amal Kumar | https://polyhaven.com/a/concrete_debris |

## 세 번째 버전 (2026-12-05, 위에서 아래로 내려가는 퍼즐 맵)

위의 텍스처와 소품을 그대로 다시 씁니다. 새로 만든 것은 T_FT2_ScrawlDown(피 글씨 "DOWN / 아래로 내려가") 하나이며, 바탕은 Concrete Wall 006이고 글씨는 스크립트로 직접 그렸습니다. 구덩이 벽 위쪽에 붙습니다.

## 버려진 시설 소품 (2026-12-05, 공포 요소 1단계)

Poly Haven의 CC0 3D 모델 glTF(1K 텍스처)를 받아 엔진 메시(.masset)로 바꿨습니다. 텍스처는 1024px BC7이고, 색은 15% 어둡게 했으며 AO를 색에 구웠습니다. 노멀 맵은 OpenGL 방식으로 받아 초록 채널을 뒤집어 DirectX 방식으로 넣었습니다. 셔터 문은 낙서 버전 대신 낙서 없는 판을 두 짝 모두에 씁니다.
에셋 위치: 메시 Content/Meshes/FlowTest2Props/SM_*, 머티리얼 Content/Materials/FlowTest2Props/M_*, 텍스처 Content/Materials/FlowTest2Props/Textures/T_*(+_N)

| 엔진 메시 | 원본 | 작가 | 링크 |
|---|---|---|---|
| SM_old_bed_frame | Old Bed Frame | Luca B | https://polyhaven.com/a/old_bed_frame |
| SM_wheelchair_01 | Wheelchair 01 | Garreth Dean | https://polyhaven.com/a/wheelchair_01 |
| SM_vintage_crutches_01 | Vintage Crutches 01 | James Ray Cock | https://polyhaven.com/a/vintage_crutches_01 |
| SM_drawer_cabinet | Drawer Cabinet | Ulan Cabanilla | https://polyhaven.com/a/drawer_cabinet |
| SM_rollershutter_door | Rollershutter Door | MP | https://polyhaven.com/a/rollershutter_door |
| SM_Barrel_01 | Barrel 01 | Jorge Camacho | https://polyhaven.com/a/Barrel_01 |
| SM_barrel_03 | Barrel 03 | Serhii Khromov | https://polyhaven.com/a/barrel_03 |
| SM_worn_metal_rack | Worn Metal Rack | Luca B | https://polyhaven.com/a/worn_metal_rack |
| SM_portable_generator | Portable Generator | James Ray Cock | https://polyhaven.com/a/portable_generator |
| SM_utility_box_01 | Utility Box 01 | James Ray Cock | https://polyhaven.com/a/utility_box_01 |
| SM_metal_office_desk | Metal Office Desk | Ulan Cabanilla | https://polyhaven.com/a/metal_office_desk |
| SM_security_camera_01 | Security Camera 01 | Alexander Otterbeck, Yann Kervran | https://polyhaven.com/a/security_camera_01 |

## 첫 번째 버전(나선 탑)에서 쓰던 것

지금 맵은 쓰지 않습니다. 512px 원본이 이 폴더에 남아 있습니다.

| 엔진 에셋 | 원본 | 작가 | 링크 |
|---|---|---|---|
| T_FT2_FloorConcrete(+_N) | Concrete Floor Damaged 01 | Rob Tuytel | https://polyhaven.com/a/concrete_floor_damaged_01 |
| T_FT2_RustMetal(+_N) | Rusty Metal 02 | Rob Tuytel | https://polyhaven.com/a/rusty_metal_02 |
| T_FT2_Asphalt | Asphalt 03 | Dario Barresi, Charlotte Baglioni | https://polyhaven.com/a/asphalt_03 |

## 공통

- 라이선스: 텍스처·3D 모델 모두 CC0 1.0 (https://polyhaven.com/license)
- 핏자국·손자국·긁힌 자국, 피 글씨("RUN / 위로 올라가", "IT'S COMING UP / 밑을 보지 마", "DOWN / 아래로 내려가"), 노랑·검정 경고 줄무늬, EXIT 표지 그림은 스크립트로 직접 그렸습니다(외부 저작물 아님). 글꼴은 DejaVu Sans Bold, WenQuanYi Zen Hei(둘 다 자유 라이선스)이며 글자 모양만 그림으로 구웠습니다.
- 노멀 맵은 DirectX 방식(nor_dx)입니다.
