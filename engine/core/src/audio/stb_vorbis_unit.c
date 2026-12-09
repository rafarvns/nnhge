/* The one translation unit that compiles stb_vorbis (third_party/stb_vorbis/README.md). Engine-owned: it includes the
   unmodified vendored stb_vorbis.c (found through the include path, engine/core/CMakeLists.txt) and adds a push-data
   rewind, which needs the decoder's private fields. Declared for core in stb_vorbis_api.hpp. */

#include "stb_vorbis.c"

/* True right after stb_vorbis_open_pushdata() when the headers ended a page, so the first audio packet starts a page:
   then nnh_stb_vorbis_rewind_pushdata() can go back to it. */
int nnh_stb_vorbis_headers_end_a_page(stb_vorbis *f)
{
   return f->next_seg == -1;
}

/* Puts a push-data decoder back in the state stb_vorbis_open_pushdata() left it in, without parsing the headers again:
   the caller then feeds the bytes from the first audio page (the `data_used` of the open). What stb_vorbis_seek_start()
   does for the pull API. Only when nnh_stb_vorbis_headers_end_a_page() was true after the open. */
void nnh_stb_vorbis_rewind_pushdata(stb_vorbis *f)
{
   stb_vorbis_flush_pushdata(f);
   f->page_crc_tests = -1; /* the next bytes start a page: no resynchronisation search */
   f->first_decode = TRUE;
   f->next_seg = -1;
   f->current_loc = 0;
   f->eof = 0;
   f->error = VORBIS__no_error;
}
