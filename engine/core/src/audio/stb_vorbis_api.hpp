#pragma once
// Declarations of the vendored stb_vorbis (third_party/stb_vorbis), with the same configuration it is
// compiled with, and of the two functions its engine-owned unit (stb_vorbis_unit.c) adds. Only audio/ogg_reader.cpp
// and audio/ogg_seek.cpp include this.

#define STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_PULLDATA_API
#include "stb_vorbis.c"
#undef STB_VORBIS_HEADER_ONLY

extern "C" {
/// True right after stb_vorbis_open_pushdata() when the headers ended a page (the first audio packet starts one).
int nnh_stb_vorbis_headers_end_a_page(stb_vorbis* f);
/// Back to the state right after the open, without parsing the headers again: feed the bytes from the first audio page.
/// Only when nnh_stb_vorbis_headers_end_a_page() was true after the open.
void nnh_stb_vorbis_rewind_pushdata(stb_vorbis* f);
}
