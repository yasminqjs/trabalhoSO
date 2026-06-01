

#ifndef __STB_INCLUDE_STB_TRUETYPE_H__
#define __STB_INCLUDE_STB_TRUETYPE_H__

#ifdef __cplusplus
extern "C" {
#endif

#define STATIC

#include <assert.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include "stdio.h"

typedef char stbtt__check_size32[sizeof(int32_t)==4 ? 1 : -1];
typedef char stbtt__check_size16[sizeof(int16_t)==2 ? 1 : -1];

// private structure
typedef struct
{
    unsigned char *data;
    int cursor;
    int size;
} stbtt__buf;


typedef struct
{
    unsigned short x0,y0,x1,y1; // coordinates of bbox in bitmap
    float xoff,yoff,xadvance;
} stbtt_bakedchar;

typedef struct
{
    float x0,y0,s0,t0; // top-left
    float x1,y1,s1,t1; // bottom-right
} stbtt_aligned_quad;

typedef struct
{
    unsigned short x0,y0,x1,y1; // coordinates of bbox in bitmap
    float xoff,yoff,xadvance;
    float xoff2,yoff2;
} stbtt_packedchar;

typedef struct stbtt_pack_context stbtt_pack_context;
#ifndef STB_RECT_PACK_VERSION
typedef struct stbrp_rect stbrp_rect;
#endif

#define POINT_SIZE(x)   (-(x))


typedef struct
{
    float font_size;
    int first_unicode_codepoint_in_range;  // if non-zero, then the chars are continuous, and this is the first codepoint
    int *array_of_unicode_codepoints;       // if non-zero, then this is an array of unicode codepoints
    int num_chars;
    stbtt_packedchar *chardata_for_range; // output
    unsigned char h_oversample, v_oversample; // don't set these, they're used internally
} stbtt_pack_range;

struct stbtt_pack_context {
    void *user_allocator_context;
    void *pack_info;
    int   width;
    int   height;
    int   stride_in_bytes;
    int   padding;
    int   skip_missing;
    unsigned int   h_oversample, v_oversample;
    unsigned char *pixels;
    void  *nodes;
};


// @TODO: don't expose this structure
typedef struct
{
    int w,h,stride;
    uint8_t * pixels;
} stbtt__bitmap;


typedef struct
{
    unsigned char  * data;              // pointer to .ttf file
    int              fontstart;         // offset of start of font

    int numGlyphs;                     // number of glyphs, needed for range checking

    int loca,head,glyf,hhea,hmtx,kern,gpos,svg; // table locations as offset from start of .ttf
    int index_map;                     // a cmap mapping for our chosen character encoding
    int indexToLocFormat;              // format needed to map from glyph index to glyph
}gl_font_t;

int stbtt_InitFont(gl_font_t *info, const unsigned char *data, int fontstart);


//////////////////////////////////////////////////////////////////////////////
//
// CHARACTER TO GLYPH-INDEX CONVERSIOn

int stbtt_FindGlyphIndex(gl_font_t *info, int unicode_codepoint);

float stbtt_ScaleForPixelHeight(gl_font_t *info, float pixels);
void stbtt_GetFontVMetrics(gl_font_t *info, int *ascent, int *descent, int *lineGap);
int  stbtt_GetGlyphBox(gl_font_t *info, int glyph_index, int *x0, int *y0, int *x1, int *y1);
void stbtt_GetGlyphHMetrics(gl_font_t *info, int glyph_index, int *advanceWidth, int *leftSideBearing);
// as above, but takes one or more glyph indices for greater efficiency

typedef struct stbtt_kerningentry
{
    int glyph1; // use stbtt_FindGlyphIndex
    int glyph2;
    int advance;
} stbtt_kerningentry;

#ifndef vmove // you can predefine these to use different values (but why?)
enum {
    vmove=1,
    vline,
    vcurve,
    vcubic
};
#endif

#ifndef stbtt_vertex // you can predefine this to use different values
// (we share this with other code at RAD)
#define stbtt_vertex_type short // can't use int16_t because that's not visible in the header file
typedef struct
{
    stbtt_vertex_type x,y,cx,cy,cx1,cy1;
    unsigned char type,padding;
} stbtt_vertex;
#endif



void stbtt_MakeGlyphBitmapSubpixel(gl_font_t *info, stbtt__bitmap *gbm, int out_w, int out_h, int out_stride, float scale, int glyph);
void stbtt_GetGlyphBitmapBoxSubpixel(gl_font_t *font, int glyph, float scale, int *ix0, int *iy0, int *ix1, int *iy1);
int stbtt_GetGlyphKernAdvance(const gl_font_t *info, int g1, int g2);
int stbtt_GetCodepointKernAdvance(const gl_font_t *info, int ch1, int ch2);

// rasterize a shape with quadratic beziers into a bitmap
void stbtt_Rasterize(stbtt__bitmap *result,        // 1-channel bitmap to draw into
                     float flatness_in_pixels,     // allowable error of curve in pixels
                     stbtt_vertex *vertices,       // array of vertices defining shape
                     int num_verts,                // number of vertices in above array
                     float scale, // translation applied to input vertices
                     int x_off, int y_off);              // context for to MALLOC


#define MACSTYLE_DONTCARE     0
#define MACSTYLE_BOLD         1
#define MACSTYLE_ITALIC       2
#define MACSTYLE_UNDERSCORE   4
#define MACSTYLE_NONE         8   // <= not same as 0, this makes us check the bitfield is 0

// returns the string (which may be big-endian double byte, e.g. for unicode)
// and puts the length in bytes in *length.
//
// some of the values for the IDs are below; for more see the truetype spec:
//     http://developer.apple.com/textfonts/TTRefMan/RM06/Chap6name.html
//     http://www.microsoft.com/typography/otspec/name.htm

enum { // platformID
    PLATFORM_ID_UNICODE   =0,
    PLATFORM_ID_MAC       =1,
    PLATFORM_ID_ISO       =2,
    PLATFORM_ID_MICROSOFT =3
};

enum { // encodingID for PLATFORM_ID_UNICODE
    UNICODE_EID_UNICODE_1_0    =0,
    UNICODE_EID_UNICODE_1_1    =1,
    UNICODE_EID_ISO_10646      =2,
    UNICODE_EID_UNICODE_2_0_BMP=3,
    UNICODE_EID_UNICODE_2_0_FULL=4
};

enum { // encodingID for PLATFORM_ID_MICROSOFT
    MS_EID_SYMBOL        =0,
    MS_EID_UNICODE_BMP   =1,
    MS_EID_SHIFTJIS      =2,
    MS_EID_UNICODE_FULL  =10
};

enum { // encodingID for PLATFORM_ID_MAC; same as Script Manager codes
    MAC_EID_ROMAN        =0,   MAC_EID_ARABIC       =4,
    MAC_EID_JAPANESE     =1,   MAC_EID_HEBREW       =5,
    MAC_EID_CHINESE_TRAD =2,   MAC_EID_GREEK        =6,
    MAC_EID_KOREAN       =3,   MAC_EID_RUSSIAN      =7
};

enum { // languageID for PLATFORM_ID_MICROSOFT; same as LCID...
    // problematic because there are e.g. 16 english LCIDs and 16 arabic LCIDs
    MS_LANG_ENGLISH     =0x0409,   MS_LANG_ITALIAN     =0x0410,
    MS_LANG_CHINESE     =0x0804,   MS_LANG_JAPANESE    =0x0411,
    MS_LANG_DUTCH       =0x0413,   MS_LANG_KOREAN      =0x0412,
    MS_LANG_FRENCH      =0x040c,   MS_LANG_RUSSIAN     =0x0419,
    MS_LANG_GERMAN      =0x0407,   MS_LANG_SPANISH     =0x0409,
    MS_LANG_HEBREW      =0x040d,   MS_LANG_SWEDISH     =0x041D
};

enum { // languageID for PLATFORM_ID_MAC
    MAC_LANG_ENGLISH      =0 ,   MAC_LANG_JAPANESE     =11,
    MAC_LANG_ARABIC       =12,   MAC_LANG_KOREAN       =23,
    MAC_LANG_DUTCH        =4 ,   MAC_LANG_RUSSIAN      =32,
    MAC_LANG_FRENCH       =1 ,   MAC_LANG_SPANISH      =6 ,
    MAC_LANG_GERMAN       =2 ,   MAC_LANG_SWEDISH      =5 ,
    MAC_LANG_HEBREW       =10,   MAC_LANG_CHINESE_SIMPLIFIED =33,
    MAC_LANG_ITALIAN      =3 ,   MAC_LANG_CHINESE_TRAD =19
};

#ifndef MAX_OVERSAMPLE
#define MAX_OVERSAMPLE   8
#endif

typedef int stbtt__test_oversample_pow2[(MAX_OVERSAMPLE & (MAX_OVERSAMPLE-1)) == 0 ? 1 : -1];


#define _NOTUSED(v)  (void)sizeof(v)

#define ttBYTE(p)     (* (uint8_t *) (p))
#define ttCHAR(p)     (* (int8_t *) (p))
#define ttFixed(p)    ttLONG(p)

#define stbtt__buf_get16(b)  stbtt__buf_get((b), 2)
#define stbtt__buf_get32(b)  stbtt__buf_get((b), 4)

#define stbtt_tag4(p,c0,c1,c2,c3) ((p)[0] == (c0) && (p)[1] == (c1) && (p)[2] == (c2) && (p)[3] == (c3))
#define stbtt_tag(p,str)           stbtt_tag4(p,str[0],str[1],str[2],str[3])

typedef int stbrp_coord;


typedef struct
{
    int width,height;
    int x,y,bottom_y;
} stbrp_context;

typedef struct
{
    unsigned char x;
} stbrp_node;

struct stbrp_rect
{
    stbrp_coord x,y;
    int id,w,h,was_packed;
};

#define _OVER_MASK  (MAX_OVERSAMPLE-1)

#define _COMPARE(a,b)  ((a)->y0 < (b)->y0)

typedef struct stbtt__edge {
    float x0,y0, x1,y1;
    int invert;
} stbtt__edge;

typedef struct
{
    float x,y;
} stbtt__point;


typedef struct
{
    int bounds;
    int started;
    float first_x, first_y;
    float x, y;
    int32_t min_x, max_x, min_y, max_y;

    stbtt_vertex *pvertices;
    int num_vertices;
} stbtt__csctx;

#define _CSCTX_INIT(bounds) {bounds,0, 0,0, 0,0, 0,0,0,0, NULL, 0}

typedef struct stbtt__active_edge
{
    struct stbtt__active_edge *next;
    float fx,fdx,fdy;
    float direction;
    float sy;
    float ey;
} stbtt__active_edge;

typedef struct stbtt__hheap_chunk
{
    struct stbtt__hheap_chunk *next;
} stbtt__hheap_chunk;

typedef struct stbtt__hheap
{
    struct stbtt__hheap_chunk *head;
    void   *first_free;
    int    num_remaining_in_head_chunk;
} stbtt__hheap;

#ifdef __cplusplus
} /* extern "C" */
#endif


#endif // __STB_INCLUDE_STB_TRUETYPE_H__
