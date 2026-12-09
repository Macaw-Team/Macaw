// miniaudio 구현부를 이 번역 단위 하나에서만 컴파일한다
// 구현부가 끌어오는 windows.h 매크로가 다른 엔진 코드와 부딪히지 않도록 따로 둔다
#pragma warning(push)
// 서드파티 구현부의 경고는 고치지 않는다
#pragma warning(disable : 4244 4245 4456 4457 4701 4996)

// ogg는 stb_vorbis로 디코딩한다. miniaudio가 선언을 보도록 헤더 부분을 먼저 넣고, 구현부는 miniaudio 뒤에 넣는다
#define STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>

#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>

#undef STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>

#pragma warning(pop)
