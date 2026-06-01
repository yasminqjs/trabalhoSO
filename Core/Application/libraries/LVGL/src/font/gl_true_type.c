/*
 * TrueTypeFont.c
 *
 *  Created on: 7 de fev de 2021
 *      Author: Samuel
 */
#include "gl_true_type.h"


stbtt_vertex MemVertex				[512]; //  __attribute__((section(".ccmram")));
float scanline_data					[512]; //  __attribute__((section(".ccmram")));
stbtt__hheap_chunk Memhheap_chunk	[512]; //  __attribute__((section(".ccmram")));
stbtt__edge MemEdge					[512]; //  __attribute__((section(".ccmram")));
stbtt__point Mempoint				[512]; //  __attribute__((section(".ccmram")));
int Memwinding_lengths				[512]; // __attribute__((section(".ccmram")));

uint16_t MemEdgeHead = 0;
uint32_t MemHead = 0;
uint32_t Memhheap_chunkHead;
#define hheapCount 64


static uint16_t ttUSHORT(uint8_t *p) { return p[0]*256 + p[1]; }
static int16_t ttSHORT(uint8_t *p)   { return p[0]*256 + p[1]; }
static uint32_t ttULONG(uint8_t *p)  { return (p[0]<<24) + (p[1]<<16) + (p[2]<<8) + p[3]; }


static int32_t  stbtt__GetGlyphClass(uint8_t *classDefTable, int glyph);
static int32_t stbtt__GetCoverageIndex(uint8_t *coverageTable, int glyph);

// @OPTIMIZE: binary search
static uint32_t stbtt__find_table(uint8_t *data, uint32_t fontstart, const char *tag)
{
    int32_t num_tables = ttUSHORT(data+fontstart+4);
    uint32_t tabledir = fontstart + 12;
    int32_t i;
    for (i=0; i < num_tables; ++i) {
        uint32_t loc = tabledir + 16*i;
        if (stbtt_tag(data+loc+0, tag))
            return ttULONG(data+loc+8);
    }
    return 0;
}

int stbtt_FindGlyphIndex(gl_font_t *info, int unicode_codepoint)
{
    uint8_t *data = info->data;
    uint32_t index_map = info->index_map;

    uint16_t format = ttUSHORT(data + index_map + 0);
    if (format == 0) { // apple byte encoding
        int32_t bytes = ttUSHORT(data + index_map + 2);
        if (unicode_codepoint < bytes-6)
            return ttBYTE(data + index_map + 6 + unicode_codepoint);
        return 0;
    } else if (format == 6) {
        uint32_t first = ttUSHORT(data + index_map + 6);
        uint32_t count = ttUSHORT(data + index_map + 8);
        if ((uint32_t) unicode_codepoint >= first && (uint32_t) unicode_codepoint < first+count)
            return ttUSHORT(data + index_map + 10 + (unicode_codepoint - first)*2);
        return 0;
    } else if (format == 2) {
        assert(0); // @TODO: high-byte mapping for japanese/chinese/korean
        return 0;
    } else if (format == 4) { // standard mapping for windows fonts: binary search collection of ranges
        uint16_t segcount = ttUSHORT(data+index_map+6) >> 1;
        uint16_t searchRange = ttUSHORT(data+index_map+8) >> 1;
        uint16_t entrySelector = ttUSHORT(data+index_map+10);
        uint16_t rangeShift = ttUSHORT(data+index_map+12) >> 1;

        // do a binary search of the segments
        uint32_t endCount = index_map + 14;
        uint32_t search = endCount;

        if (unicode_codepoint > 0xffff)
            return 0;

        // they lie from endCount .. endCount + segCount
        // but searchRange is the nearest power of two, so...
        if (unicode_codepoint >= ttUSHORT(data + search + rangeShift*2))
            search += rangeShift*2;

        // now decrement to bias correctly to find smallest
        search -= 2;
        while (entrySelector) {
            uint16_t end;
            searchRange >>= 1;
            end = ttUSHORT(data + search + searchRange*2);
            if (unicode_codepoint > end)
                search += searchRange*2;
            --entrySelector;
        }
        search += 2;

        {
            uint16_t offset, start;
            uint16_t item = (uint16_t) ((search - endCount) >> 1);

            assert(unicode_codepoint <= ttUSHORT(data + endCount + 2*item));
            start = ttUSHORT(data + index_map + 14 + segcount*2 + 2 + 2*item);
            if (unicode_codepoint < start)
                return 0;

            offset = ttUSHORT(data + index_map + 14 + segcount*6 + 2 + 2*item);
            if (offset == 0)
                return (uint16_t) (unicode_codepoint + ttSHORT(data + index_map + 14 + segcount*4 + 2 + 2*item));

            return ttUSHORT(data + offset + (unicode_codepoint-start)*2 + index_map + 14 + segcount*6 + 2 + 2*item);
        }
    } else if (format == 12 || format == 13) {
        uint32_t ngroups = ttULONG(data+index_map+12);
        int32_t low,high;
        low = 0; high = (int32_t)ngroups;
        // Binary search the right group.
        while (low < high) {
            int32_t mid = low + ((high-low) >> 1); // rounds down, so low <= mid < high
            uint32_t start_char = ttULONG(data+index_map+16+mid*12);
            uint32_t end_char = ttULONG(data+index_map+16+mid*12+4);
            if ((uint32_t) unicode_codepoint < start_char)
                high = mid;
            else if ((uint32_t) unicode_codepoint > end_char)
                low = mid+1;
            else {
                uint32_t start_glyph = ttULONG(data+index_map+16+mid*12+8);
                if (format == 12)
                    return start_glyph + unicode_codepoint-start_char;
                else // format == 13
                    return start_glyph;
            }
        }
        return 0; // not found
    }
    // @TODO
    assert(0);
    return 0;
}

static void stbtt_setvertex(stbtt_vertex *v, uint8_t type, int32_t x, int32_t y, int32_t cx, int32_t cy)
{
    v->type = type;
    v->x = (int16_t) x;
    v->y = (int16_t) y;
    v->cx = (int16_t) cx;
    v->cy = (int16_t) cy;
}

static int stbtt__GetGlyfOffset(gl_font_t *info, int glyph_index)
{
    int g1,g2;

    if (glyph_index >= info->numGlyphs) return -1; // glyph index out of range
    if (info->indexToLocFormat >= 2)    return -1; // unknown index->glyph map format

    if (info->indexToLocFormat == 0) {
        g1 = info->glyf + ttUSHORT(info->data + info->loca + glyph_index * 2) * 2;
        g2 = info->glyf + ttUSHORT(info->data + info->loca + glyph_index * 2 + 2) * 2;
    } else {
        g1 = info->glyf + ttULONG (info->data + info->loca + glyph_index * 4);
        g2 = info->glyf + ttULONG (info->data + info->loca + glyph_index * 4 + 4);
    }

    return g1==g2 ? -1 : g1; // if length is 0, return -1
}

int stbtt_GetGlyphBox(gl_font_t *info, int glyph_index, int *x0, int *y0, int *x1, int *y1)
{
    int g = stbtt__GetGlyfOffset(info, glyph_index);
    if (g < 0) return 0;

    if (x0) *x0 = ttSHORT(info->data + g + 2);
    if (y0) *y0 = ttSHORT(info->data + g + 4);
    if (x1) *x1 = ttSHORT(info->data + g + 6);
    if (y1) *y1 = ttSHORT(info->data + g + 8);

    return 1;
}


static int stbtt__close_shape(stbtt_vertex *vertices, int num_vertices, int was_off, int start_off,
                              int32_t sx, int32_t sy, int32_t scx, int32_t scy, int32_t cx, int32_t cy)
{
    if (start_off) {
        if (was_off)
            stbtt_setvertex(&vertices[num_vertices++], vcurve, (cx+scx)>>1, (cy+scy)>>1, cx,cy);
        stbtt_setvertex(&vertices[num_vertices++], vcurve, sx,sy,scx,scy);
    } else {
        if (was_off)
            stbtt_setvertex(&vertices[num_vertices++], vcurve,sx,sy,cx,cy);
        else
            stbtt_setvertex(&vertices[num_vertices++], vline,sx,sy,0,0);
    }
    return num_vertices;
}

static int stbtt__GetGlyphShapeTT(gl_font_t *info, int glyph_index, stbtt_vertex **pvertices)
{
    int16_t numberOfContours;
    uint8_t *endPtsOfContours;
    uint8_t *data = info->data;
    stbtt_vertex *vertices=0;
    int num_vertices=0;
    int g = stbtt__GetGlyfOffset(info, glyph_index);

    *pvertices = NULL;

    if (g < 0) return 0;

    numberOfContours = ttSHORT(data + g);

    if (numberOfContours > 0) {
        uint8_t flags=0,flagcount;
        int32_t ins, i,j=0,m,n, next_move, was_off=0, off, start_off=0;
        int32_t x,y,cx,cy,sx,sy, scx,scy;
        uint8_t *points;
        endPtsOfContours = (data + g + 10);
        ins = ttUSHORT(data + g + 10 + numberOfContours * 2);
        points = data + g + 10 + numberOfContours * 2 + 2 + ins;

        n = 1+ttUSHORT(endPtsOfContours + numberOfContours*2-2);

        m = n + 2*numberOfContours;  // a loose bound on how many vertices we might need

        vertices = (stbtt_vertex *)MemVertex + MemHead;
        MemHead += m + 1;

        if (vertices == 0)
            return 0;

        next_move = 0;
        flagcount=0;

        // in first pass, we load uninterpreted data into the allocated array
        // above, shifted to the end of the array so we won't overwrite it when
        // we create our final data starting from the front

        off = m - n; // starting offset for uninterpreted data, regardless of how m ends up being calculated

        // first load flags

        for (i=0; i < n; ++i) {
            if (flagcount == 0) {
                flags = *points++;
                if (flags & 8)
                    flagcount = *points++;
            } else
                --flagcount;
            vertices[off+i].type = flags;
        }

        // now load x coordinates
        x=0;
        for (i=0; i < n; ++i) {
            flags = vertices[off+i].type;
            if (flags & 2) {
                int16_t dx = *points++;
                x += (flags & 16) ? dx : -dx; // ???
            } else {
                if (!(flags & 16)) {
                    x = x + (int16_t) (points[0]*256 + points[1]);
                    points += 2;
                }
            }
            vertices[off+i].x = (int16_t) x;
        }

        // now load y coordinates
        y=0;
        for (i=0; i < n; ++i) {
            flags = vertices[off+i].type;
            if (flags & 4) {
                int16_t dy = *points++;
                y += (flags & 32) ? dy : -dy; // ???
            } else {
                if (!(flags & 32)) {
                    y = y + (int16_t) (points[0]*256 + points[1]);
                    points += 2;
                }
            }
            vertices[off+i].y = (int16_t) y;
        }

        // now convert them to our format
        num_vertices=0;
        sx = sy = cx = cy = scx = scy = 0;
        for (i=0; i < n; ++i) {
            flags = vertices[off+i].type;
            x     = (int16_t) vertices[off+i].x;
            y     = (int16_t) vertices[off+i].y;

            if (next_move == i) {
                if (i != 0)
                    num_vertices = stbtt__close_shape(vertices, num_vertices, was_off, start_off, sx,sy,scx,scy,cx,cy);

                // now start the new one
                start_off = !(flags & 1);
                if (start_off) {
                    // if we start off with an off-curve point, then when we need to find a point on the curve
                    // where we can start, and we need to save some state for when we wraparound.
                    scx = x;
                    scy = y;
                    if (!(vertices[off+i+1].type & 1)) {
                        // next point is also a curve point, so interpolate an on-point curve
                        sx = (x + (int32_t) vertices[off+i+1].x) >> 1;
                        sy = (y + (int32_t) vertices[off+i+1].y) >> 1;
                    } else {
                        // otherwise just use the next point as our start point
                        sx = (int32_t) vertices[off+i+1].x;
                        sy = (int32_t) vertices[off+i+1].y;
                        ++i; // we're using point i+1 as the starting point, so skip it
                    }
                } else {
                    sx = x;
                    sy = y;
                }
                stbtt_setvertex(&vertices[num_vertices++], vmove,sx,sy,0,0);
                was_off = 0;
                next_move = 1 + ttUSHORT(endPtsOfContours+j*2);
                ++j;
            } else {
                if (!(flags & 1)) { // if it's a curve
                    if (was_off) // two off-curve control points in a row means interpolate an on-curve midpoint
                        stbtt_setvertex(&vertices[num_vertices++], vcurve, (cx+x)>>1, (cy+y)>>1, cx, cy);
                    cx = x;
                    cy = y;
                    was_off = 1;
                } else {
                    if (was_off)
                        stbtt_setvertex(&vertices[num_vertices++], vcurve, x,y, cx, cy);
                    else
                        stbtt_setvertex(&vertices[num_vertices++], vline, x,y,0,0);
                    was_off = 0;
                }
            }
        }
        num_vertices = stbtt__close_shape(vertices, num_vertices, was_off, start_off, sx,sy,scx,scy,cx,cy);
    } else if (numberOfContours < 0) {
        // Compound shapes.
        int more = 1;
        uint8_t *comp = data + g + 10;
        num_vertices = 0;
        vertices = 0;
        while (more) {
            uint16_t flags, gidx;
            int comp_num_verts = 0, i;
            stbtt_vertex *comp_verts = 0, *tmp = 0;
            float mtx[6] = {1,0,0,1,0,0}, m, n;

            flags = ttSHORT(comp); comp+=2;
            gidx = ttSHORT(comp); comp+=2;

            if (flags & 2) { // XY values
                if (flags & 1) { // shorts
                    mtx[4] = ttSHORT(comp); comp+=2;
                    mtx[5] = ttSHORT(comp); comp+=2;
                } else {
                    mtx[4] = ttCHAR(comp); comp+=1;
                    mtx[5] = ttCHAR(comp); comp+=1;
                }
            }
            else {
                // @TODO handle matching point
                assert(0);
            }
            if (flags & (1<<3)) { // WE_HAVE_A_SCALE
                mtx[0] = mtx[3] = ttSHORT(comp)/16384.0f; comp+=2;
                mtx[1] = mtx[2] = 0;
            } else if (flags & (1<<6)) { // WE_HAVE_AN_X_AND_YSCALE
                mtx[0] = ttSHORT(comp)/16384.0f; comp+=2;
                mtx[1] = mtx[2] = 0;
                mtx[3] = ttSHORT(comp)/16384.0f; comp+=2;
            } else if (flags & (1<<7)) { // WE_HAVE_A_TWO_BY_TWO
                mtx[0] = ttSHORT(comp)/16384.0f; comp+=2;
                mtx[1] = ttSHORT(comp)/16384.0f; comp+=2;
                mtx[2] = ttSHORT(comp)/16384.0f; comp+=2;
                mtx[3] = ttSHORT(comp)/16384.0f; comp+=2;
            }

            // Find transformation scales.
            m = (float) sqrt(mtx[0]*mtx[0] + mtx[1]*mtx[1]);
            n = (float) sqrt(mtx[2]*mtx[2] + mtx[3]*mtx[3]);

            // Get indexed glyph.
            comp_num_verts = stbtt__GetGlyphShapeTT(info, gidx, &comp_verts);
            if (comp_num_verts > 0) {
                // Transform vertices.
                for (i = 0; i < comp_num_verts; ++i) {
                    stbtt_vertex* v = &comp_verts[i];
                    stbtt_vertex_type x,y;
                    x=v->x; y=v->y;
                    v->x = (stbtt_vertex_type)(m * (mtx[0]*x + mtx[2]*y + mtx[4]));
                    v->y = (stbtt_vertex_type)(n * (mtx[1]*x + mtx[3]*y + mtx[5]));
                    x=v->cx; y=v->cy;
                    v->cx = (stbtt_vertex_type)(m * (mtx[0]*x + mtx[2]*y + mtx[4]));
                    v->cy = (stbtt_vertex_type)(n * (mtx[1]*x + mtx[3]*y + mtx[5]));
                }
                // Append vertices.
                tmp = (stbtt_vertex *)MemVertex + MemHead;
                MemHead += (num_vertices + comp_num_verts) + 1;

                if (num_vertices > 0) memcpy(tmp, vertices, num_vertices*sizeof(stbtt_vertex));
                memcpy(tmp+num_vertices, comp_verts, comp_num_verts*sizeof(stbtt_vertex));
                vertices = tmp;
                num_vertices += comp_num_verts;
            }
            // More components ?
            more = flags & (1<<5);
        }
    } else {
        // numberOfCounters == 0, do nothing
    }

    *pvertices = vertices;
    return num_vertices;
}


// Define to assert(x) if you want to break on unimplemented formats.
#define GPOS_TODO_assert(x)


float stbtt_ScaleForPixelHeight(gl_font_t *info, float height)
{
    int fheight = ttSHORT(info->data + info->hhea + 4) - ttSHORT(info->data + info->hhea + 6);
    return (float) height / fheight;
}

void stbtt_GetFontVMetrics(gl_font_t *info, int *ascent, int *descent, int *lineGap)
{
    if (ascent ) *ascent  = ttSHORT(info->data+info->hhea + 4);
    if (descent) *descent = ttSHORT(info->data+info->hhea + 6);
    if (lineGap) *lineGap = ttSHORT(info->data+info->hhea + 8);
}

void stbtt_GetGlyphHMetrics(gl_font_t *info, int glyph_index, int *advanceWidth, int *leftSideBearing)
{
    uint16_t numOfLongHorMetrics = ttUSHORT(info->data+info->hhea + 34);
    if (glyph_index < numOfLongHorMetrics) {
        if (advanceWidth)     *advanceWidth    = ttSHORT(info->data + info->hmtx + 4*glyph_index);
        if (leftSideBearing)  *leftSideBearing = ttSHORT(info->data + info->hmtx + 4*glyph_index + 2);
    } else {
        if (advanceWidth)     *advanceWidth    = ttSHORT(info->data + info->hmtx + 4*(numOfLongHorMetrics-1));
        if (leftSideBearing)  *leftSideBearing = ttSHORT(info->data + info->hmtx + 4*numOfLongHorMetrics + 2*(glyph_index - numOfLongHorMetrics));
    }
}

//////////////////////////////////////////////////////////////////////////////
//
// antialiasing software rasterizer
//

void stbtt_GetGlyphBitmapBoxSubpixel(gl_font_t *font, int glyph, float scale, int *ix0, int *iy0, int *ix1, int *iy1)
{
    int x0=0,y0=0,x1,y1; // =0 suppresses compiler warning
    if (!stbtt_GetGlyphBox(font, glyph, &x0,&y0,&x1,&y1)) {
        // e.g. space character
        if (ix0) *ix0 = 0;
        if (iy0) *iy0 = 0;
        if (ix1) *ix1 = 0;
        if (iy1) *iy1 = 0;
    } else {
        // move to integral bboxes (treating pixels as little squares, what pixels get touched)?
        if (ix0) *ix0 = floor( x0 * scale);
        if (iy0) *iy0 = floor(-y1 * scale);
        if (ix1) *ix1 = ceil ( x1 * scale);
        if (iy1) *iy1 = ceil (-y0 * scale);
    }
}

//////////////////////////////////////////////////////////////////////////////
//
//  Rasterizer

static void *stbtt__hheap_alloc(stbtt__hheap *hh, size_t size)
{
    if (hh->first_free) {
        void *p = hh->first_free;
        hh->first_free = * (void **) p;
        return p;
    } else
    {
        if (hh->num_remaining_in_head_chunk == 0)
        {
            stbtt__hheap_chunk *c = (stbtt__hheap_chunk *) Memhheap_chunk + Memhheap_chunkHead;

            Memhheap_chunkHead += (sizeof(stbtt__hheap_chunk) + size * hheapCount);

            if (c == NULL)
                return NULL;
            c->next = hh->head;
            hh->head = c;
            hh->num_remaining_in_head_chunk = hheapCount;
        }
        --hh->num_remaining_in_head_chunk;
        return (char *) (hh->head) + sizeof(stbtt__hheap_chunk) + size * hh->num_remaining_in_head_chunk;
    }
}


static stbtt__active_edge *stbtt__new_active(stbtt__hheap *hh, stbtt__edge *e, int off_x, float start_point)
{
    stbtt__active_edge *z = (stbtt__active_edge *) stbtt__hheap_alloc(hh, sizeof(*z));
    float dxdy = (e->x1 - e->x0) / (e->y1 - e->y0);
    assert(z != NULL);
    //assert(e->y0 <= start_point);
    if (!z) return z;
    z->fdx = dxdy;
    z->fdy = dxdy != 0.0f ? (1.0f/dxdy) : 0.0f;
    z->fx = e->x0 + dxdy * (start_point - e->y0);
    z->fx -= off_x;
    z->direction = e->invert ? 1.0f : -1.0f;
    z->sy = e->y0;
    z->ey = e->y1;
    z->next = 0;
    return z;
}



// the edge passed in here does not cross the vertical line at x or the vertical line at x+1
// (i.e. it has already been clipped to those)
static void stbtt__handle_clipped_edge(float *scanline, int x, stbtt__active_edge *e, float x0, float y0, float x1, float y1)
{
    if (y0 == y1) return;
    assert(y0 < y1);
    assert(e->sy <= e->ey);
    if (y0 > e->ey) return;
    if (y1 < e->sy) return;
    if (y0 < e->sy) {
        x0 += (x1-x0) * (e->sy - y0) / (y1-y0);
        y0 = e->sy;
    }
    if (y1 > e->ey) {
        x1 += (x1-x0) * (e->ey - y1) / (y1-y0);
        y1 = e->ey;
    }

    if (x0 == x)
        assert(x1 <= x+1);
    else if (x0 == x+1)
        assert(x1 >= x);
    else if (x0 <= x)
        assert(x1 <= x);
    else if (x0 >= x+1)
        assert(x1 >= x+1);
    else
        assert(x1 >= x && x1 <= x+1);

    if (x0 <= x && x1 <= x)
        scanline[x] += e->direction * (y1-y0);
    else if (!(x0 >= x+1 && x1 >= x+1))
    {
        assert(x0 >= x && x0 <= x+1 && x1 >= x && x1 <= x+1);
        scanline[x] += e->direction * (y1-y0) * (1-((x0-x)+(x1-x))/2); // coverage = 1 - average x position
    }
}

static void stbtt__fill_active_edges_new(float *scanline, float *scanline_fill, int len, stbtt__active_edge *e, float y_top)
{
    float y_bottom = y_top+1;

    while (e) {
        // brute force every pixel

        // compute intersection points with top & bottom
        assert(e->ey >= y_top);

        if (e->fdx == 0) {
            float x0 = e->fx;
            if (x0 < len) {
                if (x0 >= 0) {
                    stbtt__handle_clipped_edge(scanline,(int) x0,e, x0,y_top, x0,y_bottom);
                    stbtt__handle_clipped_edge(scanline_fill-1,(int) x0+1,e, x0,y_top, x0,y_bottom);
                } else {
                    stbtt__handle_clipped_edge(scanline_fill-1,0,e, x0,y_top, x0,y_bottom);
                }
            }
        } else {
            float x0 = e->fx;
            float dx = e->fdx;
            float xb = x0 + dx;
            float x_top, x_bottom;
            float sy0,sy1;
            float dy = e->fdy;
            assert(e->sy <= y_bottom && e->ey >= y_top);

            // compute endpoints of line segment clipped to this scanline (if the
            // line segment starts on this scanline. x0 is the intersection of the
            // line with y_top, but that may be off the line segment.
            if (e->sy > y_top) {
                x_top = x0 + dx * (e->sy - y_top);
                sy0 = e->sy;
            } else {
                x_top = x0;
                sy0 = y_top;
            }
            if (e->ey < y_bottom) {
                x_bottom = x0 + dx * (e->ey - y_top);
                sy1 = e->ey;
            } else {
                x_bottom = xb;
                sy1 = y_bottom;
            }

            if (x_top >= 0 && x_bottom >= 0 && x_top < len && x_bottom < len) {
                // from here on, we don't have to range check x values

                if ((int) x_top == (int) x_bottom) {
                    float height;
                    // simple case, only spans one pixel
                    int x = (int) x_top;
                    height = sy1 - sy0;
                    assert(x >= 0 && x < len);
                    scanline[x] += e->direction * (1-((x_top - x) + (x_bottom-x))/2)  * height;
                    scanline_fill[x] += e->direction * height; // everything right of this pixel is filled
                } else {
                    int x,x1,x2;
                    float y_crossing, step, sign, area;
                    // covers 2+ pixels
                    if (x_top > x_bottom) {
                        // flip scanline vertically; signed area is the same
                        float t;
                        sy0 = y_bottom - (sy0 - y_top);
                        sy1 = y_bottom - (sy1 - y_top);
                        t = sy0, sy0 = sy1, sy1 = t;
                        t = x_bottom, x_bottom = x_top, x_top = t;
                        dx = -dx;
                        dy = -dy;
                        t = x0, x0 = xb, xb = t;
                    }

                    x1 = (int) x_top;
                    x2 = (int) x_bottom;
                    // compute intersection with y axis at x1+1
                    y_crossing = (x1+1 - x0) * dy + y_top;

                    sign = e->direction;
                    // area of the rectangle covered from y0..y_crossing
                    area = sign * (y_crossing-sy0);
                    // area of the triangle (x_top,y0), (x+1,y0), (x+1,y_crossing)
                    scanline[x1] += area * (1-((x_top - x1)+(x1+1-x1))/2);

                    step = sign * dy;
                    for (x = x1+1; x < x2; ++x) {
                        scanline[x] += area + step/2;
                        area += step;
                    }
                    y_crossing += dy * (x2 - (x1+1));

                    assert(fabs(area) <= 1.01f);

                    scanline[x2] += area + sign * (1-((x2-x2)+(x_bottom-x2))/2) * (sy1-y_crossing);

                    scanline_fill[x2] += sign * (sy1-sy0);
                }
            } else {
                // if edge goes outside of box we're drawing, we require
                // clipping logic. since this does not match the intended use
                // of this library, we use a different, very slow brute
                // force implementation
                int x;
                for (x=0; x < len; ++x) {
                    // cases:
                    //
                    // there can be up to two intersections with the pixel. any intersection
                    // with left or right edges can be handled by splitting into two (or three)
                    // regions. intersections with top & bottom do not necessitate case-wise logic.
                    //
                    // the old way of doing this found the intersections with the left & right edges,
                    // then used some simple logic to produce up to three segments in sorted order
                    // from top-to-bottom. however, this had a problem: if an x edge was epsilon
                    // across the x border, then the corresponding y position might not be distinct
                    // from the other y segment, and it might ignored as an empty segment. to avoid
                    // that, we need to explicitly produce segments based on x positions.

                    // rename variables to clearly-defined pairs
                    float y0 = y_top;
                    float x1 = (float) (x);
                    float x2 = (float) (x+1);
                    float x3 = xb;
                    float y3 = y_bottom;

                    // x = e->x + e->dx * (y-y_top)
                    // (y-y_top) = (x - e->x) / e->dx
                    // y = (x - e->x) / e->dx + y_top
                    float y1 = (x - x0) / dx + y_top;
                    float y2 = (x+1 - x0) / dx + y_top;

                    if (x0 < x1 && x3 > x2) {         // three segments descending down-right
                        stbtt__handle_clipped_edge(scanline,x,e, x0,y0, x1,y1);
                        stbtt__handle_clipped_edge(scanline,x,e, x1,y1, x2,y2);
                        stbtt__handle_clipped_edge(scanline,x,e, x2,y2, x3,y3);
                    } else if (x3 < x1 && x0 > x2) {  // three segments descending down-left
                        stbtt__handle_clipped_edge(scanline,x,e, x0,y0, x2,y2);
                        stbtt__handle_clipped_edge(scanline,x,e, x2,y2, x1,y1);
                        stbtt__handle_clipped_edge(scanline,x,e, x1,y1, x3,y3);
                    } else if (x0 < x1 && x3 > x1) {  // two segments across x, down-right
                        stbtt__handle_clipped_edge(scanline,x,e, x0,y0, x1,y1);
                        stbtt__handle_clipped_edge(scanline,x,e, x1,y1, x3,y3);
                    } else if (x3 < x1 && x0 > x1) {  // two segments across x, down-left
                        stbtt__handle_clipped_edge(scanline,x,e, x0,y0, x1,y1);
                        stbtt__handle_clipped_edge(scanline,x,e, x1,y1, x3,y3);
                    } else if (x0 < x2 && x3 > x2) {  // two segments across x+1, down-right
                        stbtt__handle_clipped_edge(scanline,x,e, x0,y0, x2,y2);
                        stbtt__handle_clipped_edge(scanline,x,e, x2,y2, x3,y3);
                    } else if (x3 < x2 && x0 > x2) {  // two segments across x+1, down-left
                        stbtt__handle_clipped_edge(scanline,x,e, x0,y0, x2,y2);
                        stbtt__handle_clipped_edge(scanline,x,e, x2,y2, x3,y3);
                    } else {  // one segment
                        stbtt__handle_clipped_edge(scanline,x,e, x0,y0, x3,y3);
                    }
                }
            }
        }
        e = e->next;
    }
}


// directly AA rasterize edges w/o supersampling
static void stbtt__rasterize_sorted_edges(stbtt__bitmap *result, stbtt__edge *e, int n, int vsubsample, int off_x, int off_y)
{
    stbtt__hheap hh = { 0, 0, 0 };
    stbtt__active_edge *active = NULL;
    int y,j=0, i;
    float *scanline, *scanline2;

    _NOTUSED(vsubsample);

    scanline = scanline_data;

    scanline2 = scanline + result->w;

    y = off_y;
    e[n].y0 = (float) (off_y + result->h) + 1;

    while (j < result->h)
    {
        // find center of pixel for this scanline
        float scan_y_top    = y + 0.0f;
        float scan_y_bottom = y + 1.0f;
        stbtt__active_edge **step = &active;

        memset(scanline , 0, result->w*sizeof(scanline[0]));
        memset(scanline2, 0, (result->w+1)*sizeof(scanline[0]));

        // update all active edges;
        // remove all active edges that terminate before the top of this scanline
        while (*step)
        {
            stbtt__active_edge * z = *step;
            if (z->ey <= scan_y_top)
            {
                *step = z->next; // delete from list
                assert(z->direction);
                z->direction = 0;
                *(void **) z = hh.first_free;
                hh.first_free = z;
            }
            else
            {
                step = &((*step)->next); // advance through list
            }
        }

        // insert all edges that start before the bottom of this scanline
        while (e->y0 <= scan_y_bottom) {
            if (e->y0 != e->y1) {
                stbtt__active_edge *z = stbtt__new_active(&hh, e, off_x, scan_y_top);
                if (z != NULL) {
                    if (j == 0 && off_y != 0) {
                        if (z->ey < scan_y_top) {
                            // this can happen due to subpixel positioning and some kind of fp rounding error i think
                            z->ey = scan_y_top;
                        }
                    }
                    assert(z->ey >= scan_y_top); // if we get really unlucky a tiny bit of an edge can be out of bounds
                    // insert at front
                    z->next = active;
                    active = z;
                }
            }
            ++e;
        }

        // now process all active edges
        if (active)
            stbtt__fill_active_edges_new(scanline, scanline2+1, result->w, active, scan_y_top);

        {
            float sum = 0;

            for (i=0; i < result->w; ++i)
            {
                float k;
                int m;
                sum += scanline2[i];
                k = scanline[i] + sum;
                k = (float) fabs(k)*255 + 0.5f;
                m = (int) k;
                result->pixels[j*result->stride + i] = m;
            }

        }
        // advance all the edges
        step = &active;
        while (*step) {
            stbtt__active_edge *z = *step;
            z->fx += z->fdx; // advance to position for current scanline
            step = &((*step)->next); // advance through list
        }

        ++y;
        ++j;
    }
    memset(Memhheap_chunk, 0, Memhheap_chunkHead);
    Memhheap_chunkHead = 0;
}


static void stbtt__sort_edges_ins_sort(stbtt__edge *p, int n)
{
    int i,j;
    for (i=1; i < n; ++i) {
        stbtt__edge t = p[i], *a = &t;
        j = i;
        while (j > 0) {
            stbtt__edge *b = &p[j-1];
            int c = _COMPARE(a,b);
            if (!c) break;
            p[j] = p[j-1];
            --j;
        }
        if (i != j)
            p[j] = t;
    }
}

static void stbtt__sort_edges_quicksort(stbtt__edge *p, int n)
{
    /* threshold for transitioning to insertion sort */
    while (n > 12) {
        stbtt__edge t;
        int c01,c12,c,m,i,j;

        /* compute median of three */
        m = n >> 1;
        c01 = _COMPARE(&p[0],&p[m]);
        c12 = _COMPARE(&p[m],&p[n-1]);
        /* if 0 >= mid >= end, or 0 < mid < end, then use mid */
        if (c01 != c12) {
            /* otherwise, we'll need to swap something else to middle */
            int z;
            c = _COMPARE(&p[0],&p[n-1]);
            /* 0>mid && mid<n:  0>n => n; 0<n => 0 */
            /* 0<mid && mid>n:  0>n => 0; 0<n => n */
            z = (c == c12) ? 0 : n-1;
            t = p[z];
            p[z] = p[m];
            p[m] = t;
        }
        /* now p[m] is the median-of-three */
        /* swap it to the beginning so it won't move around */
        t = p[0];
        p[0] = p[m];
        p[m] = t;

        /* partition loop */
        i=1;
        j=n-1;
        for(;;) {
            /* handling of equality is crucial here */
            /* for sentinels & efficiency with duplicates */
            for (;;++i) {
                if (!_COMPARE(&p[i], &p[0])) break;
            }
            for (;;--j) {
                if (!_COMPARE(&p[0], &p[j])) break;
            }
            /* make sure we haven't crossed */
            if (i >= j) break;
            t = p[i];
            p[i] = p[j];
            p[j] = t;

            ++i;
            --j;
        }
        /* recurse on smaller side, iterate on larger */
        if (j < (n-i)) {
            stbtt__sort_edges_quicksort(p,j);
            p = p+i;
            n = n-i;
        } else {
            stbtt__sort_edges_quicksort(p+i, n-i);
            n = j;
        }
    }
}

static void stbtt__sort_edges(stbtt__edge *p, int n)
{
    stbtt__sort_edges_quicksort(p, n);
    stbtt__sort_edges_ins_sort(p, n);
}

static void stbtt__rasterize(stbtt__bitmap *result, stbtt__point *pts, int *wcount, int windings, float scale, int off_x, int off_y)
{
    stbtt__edge *e;
    int n,i,j,k,m;
    int vsubsample = 1;
    n = 0;
    for (i=0; i < windings; ++i)
        n += wcount[i];

    e = (stbtt__edge *) MemEdge;

    if (e == 0) return;
    n = 0;

    m=0;
    for (i=0; i < windings; ++i) {
        stbtt__point *p = pts + m;
        m += wcount[i];
        j = wcount[i]-1;
        for (k=0; k < wcount[i]; j=k++) {
            int a=k,b=j;
            // skip the edge if horizontal
            if (p[j].y == p[k].y)
                continue;
            // add edge from j to k to the list
            e[n].invert = 0;
            if (p[j].y > p[k].y)
            {
                e[n].invert = 1;
                a=j,b=k;
            }
            e[n].x0 = p[a].x * scale;
            e[n].y0 = (p[a].y * (-scale)) * vsubsample;
            e[n].x1 = p[b].x * scale;
            e[n].y1 = (p[b].y * (-scale)) * vsubsample;
            ++n;
        }
    }

    // now sort the edges by their highest point (should snap to integer, and then by x)
    //sort(e, n, sizeof(e[0]), stbtt__edge_compare);
    stbtt__sort_edges(e, n);

    // now, traverse the scanlines and find the intersections on each scanline, use xor winding rule
    stbtt__rasterize_sorted_edges(result, e, n, vsubsample, off_x, off_y);

    memset(e, 0, n * sizeof(stbtt__edge));
}

static void stbtt__add_point(stbtt__point *points, int n, float x, float y)
{
    if (!points) return; // during first pass, it's unallocated
    points[n].x = x;
    points[n].y = y;
}

// tessellate until threshold p is happy... @TODO warped to compensate for non-linear stretching
static int stbtt__tesselate_curve(stbtt__point *points, int *num_points, float x0, float y0, float x1, float y1, float x2, float y2, float objspace_flatness_squared, int n)
{
    // midpoint
    float mx = (x0 + 2*x1 + x2)/4;
    float my = (y0 + 2*y1 + y2)/4;
    // versus directly drawn line
    float dx = (x0+x2)/2 - mx;
    float dy = (y0+y2)/2 - my;
    if (n > 16) // 65536 segments on one curve better be enough!
        return 1;
    if (dx*dx+dy*dy > objspace_flatness_squared) { // half-pixel error allowed... need to be smaller if AA
        stbtt__tesselate_curve(points, num_points, x0,y0, (x0+x1)/2.0f,(y0+y1)/2.0f, mx,my, objspace_flatness_squared,n+1);
        stbtt__tesselate_curve(points, num_points, mx,my, (x1+x2)/2.0f,(y1+y2)/2.0f, x2,y2, objspace_flatness_squared,n+1);
    } else {
        stbtt__add_point(points, *num_points,x2,y2);
        *num_points = *num_points+1;
    }
    return 1;
}

static void stbtt__tesselate_cubic(stbtt__point *points, int *num_points, float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, float objspace_flatness_squared, int n)
{
    // @TODO this "flatness" calculation is just made-up nonsense that seems to work well enough
    float dx0 = x1-x0;
    float dy0 = y1-y0;
    float dx1 = x2-x1;
    float dy1 = y2-y1;
    float dx2 = x3-x2;
    float dy2 = y3-y2;
    float dx = x3-x0;
    float dy = y3-y0;
    float longlen = (float) (sqrt(dx0*dx0+dy0*dy0)+sqrt(dx1*dx1+dy1*dy1)+sqrt(dx2*dx2+dy2*dy2));
    float shortlen = (float) sqrt(dx*dx+dy*dy);
    float flatness_squared = longlen*longlen-shortlen*shortlen;

    if (n > 16) // 65536 segments on one curve better be enough!
        return;

    if (flatness_squared > objspace_flatness_squared) {
        float x01 = (x0+x1)/2;
        float y01 = (y0+y1)/2;
        float x12 = (x1+x2)/2;
        float y12 = (y1+y2)/2;
        float x23 = (x2+x3)/2;
        float y23 = (y2+y3)/2;

        float xa = (x01+x12)/2;
        float ya = (y01+y12)/2;
        float xb = (x12+x23)/2;
        float yb = (y12+y23)/2;

        float mx = (xa+xb)/2;
        float my = (ya+yb)/2;

        stbtt__tesselate_cubic(points, num_points, x0,y0, x01,y01, xa,ya, mx,my, objspace_flatness_squared,n+1);
        stbtt__tesselate_cubic(points, num_points, mx,my, xb,yb, x23,y23, x3,y3, objspace_flatness_squared,n+1);
    } else {
        stbtt__add_point(points, *num_points,x3,y3);
        *num_points = *num_points+1;
    }
}


// returns number of contours
static stbtt__point *stbtt_FlattenCurves(stbtt_vertex *vertices, int num_verts, float objspace_flatness, int **contour_lengths, int *num_contours)
{
    stbtt__point *points=0;
    int num_points=0;

    float objspace_flatness_squared = objspace_flatness * objspace_flatness;
    int i,n=0,start=0, pass;

    // count how many "moves" there are to get the contour count
    for (i=0; i < num_verts; ++i)
        if (vertices[i].type == vmove)
            ++n;

    *num_contours = n;
    if (n == 0) return 0;

    if (*contour_lengths == 0) {
        *num_contours = 0;
        return 0;
    }

    // make two passes through the points so we don't need to realloc
    for (pass=0; pass < 2; ++pass) {
        float x=0,y=0;
        if (pass == 1) {
            points = (stbtt__point *) Mempoint;
        }
        num_points = 0;
        n= -1;
        for (i=0; i < num_verts; ++i)
        {
            switch (vertices[i].type)
            {
            case vmove:
                // start the next contour
                if (n >= 0)
                    (*contour_lengths)[n] = num_points - start;
                ++n;
                start = num_points;

                x = vertices[i].x, y = vertices[i].y;
                stbtt__add_point(points, num_points++, x,y);
                break;
            case vline:
                x = vertices[i].x, y = vertices[i].y;
                stbtt__add_point(points, num_points++, x, y);
                break;
            case vcurve:
                stbtt__tesselate_curve(points, &num_points, x,y,
                                       vertices[i].cx, vertices[i].cy,
                                       vertices[i].x,  vertices[i].y,
                                       objspace_flatness_squared, 0);
                x = vertices[i].x, y = vertices[i].y;
                break;
            case vcubic:
                stbtt__tesselate_cubic(points, &num_points, x,y,
                                       vertices[i].cx, vertices[i].cy,
                                       vertices[i].cx1, vertices[i].cy1,
                                       vertices[i].x,  vertices[i].y,
                                       objspace_flatness_squared, 0);
                x = vertices[i].x, y = vertices[i].y;
                break;
            }
        }
        (*contour_lengths)[n] = num_points - start;
    }

    return points;
}

void stbtt_Rasterize(stbtt__bitmap *result, float flatness_in_pixels, stbtt_vertex *vertices, int num_verts, float scale, int x_off, int y_off)
{
    int winding_count      = 0;
    int *winding_lengths   = Memwinding_lengths;
    stbtt__point * windings = stbtt_FlattenCurves(vertices, num_verts, flatness_in_pixels / scale, &winding_lengths, &winding_count);
    if (windings)
    {
        stbtt__rasterize(result, windings, winding_lengths, winding_count, scale, x_off, y_off);
        memset(winding_lengths, 0, 64 * sizeof(int));
        memset(windings, 0 , 512 * sizeof(stbtt__point));
    }
}

void stbtt_MakeGlyphBitmapSubpixel(gl_font_t *info, stbtt__bitmap * gbm, int out_w, int out_h, int out_stride, float scale, int glyph)
{
    int ix0,iy0;
    stbtt_vertex *vertices;
    int num_verts = stbtt__GetGlyphShapeTT(info, glyph, &vertices);

    stbtt_GetGlyphBitmapBoxSubpixel(info, glyph, scale, &ix0,&iy0,0,0);
    gbm->w = out_w;
    gbm->h = out_h;
    gbm->stride = out_stride;

    if (gbm->w && gbm->h)
        stbtt_Rasterize(gbm, 0.35f, vertices, num_verts, scale, ix0,iy0);

    memset(MemVertex, 0, (MemHead + 1 )* sizeof(stbtt_vertex));
    MemHead = 0;
}

int stbtt_InitFont(gl_font_t *info, const unsigned char *data, int fontstart)
{
    uint32_t cmap, t;
    int32_t i,numTables;

    info->data = (unsigned char *)data;
    info->fontstart = fontstart;

    cmap =       stbtt__find_table((unsigned char *)data, fontstart, "cmap"); // required
    info->loca = stbtt__find_table((unsigned char *)data, fontstart, "loca"); // required
    info->head = stbtt__find_table((unsigned char *)data, fontstart, "head"); // required
    info->glyf = stbtt__find_table((unsigned char *)data, fontstart, "glyf"); // required
    info->hhea = stbtt__find_table((unsigned char *)data, fontstart, "hhea"); // required
    info->hmtx = stbtt__find_table((unsigned char *)data, fontstart, "hmtx"); // required

    if (!cmap || !info->head || !info->hhea || !info->hmtx)
        return 0;
    if (info->glyf)
    {
        // required for truetype
        if (!info->loca) return 0;
    }

    t = stbtt__find_table((unsigned char *)data, fontstart, "maxp");
    if (t)
        info->numGlyphs = ttUSHORT((unsigned char *)data+t+4);
    else
        info->numGlyphs = 0xffff;

    // find a cmap encoding table we understand *now* to avoid searching
    // later. (todo: could make this installable)
    // the same regardless of glyph.
    numTables = ttUSHORT((unsigned char *)data + cmap + 2);
    info->index_map = 0;
    for (i=0; i < numTables; ++i) {
        uint32_t encoding_record = cmap + 4 + 8 * i;
        // find an encoding we understand:
        switch(ttUSHORT((unsigned char *)data+encoding_record)) {
        case PLATFORM_ID_MICROSOFT:
            switch (ttUSHORT((unsigned char *)data+encoding_record+2)) {
            case MS_EID_UNICODE_BMP:
            case MS_EID_UNICODE_FULL:
                // MS/Unicode
                info->index_map = cmap + ttULONG((unsigned char *)data+encoding_record+4);
                break;
            }
            break;
        case PLATFORM_ID_UNICODE:
            // Mac/iOS has these
            // all the encodingIDs are unicode, so we don't bother to check it
            info->index_map = cmap + ttULONG((unsigned char *)data+encoding_record+4);
            break;
        }
    }
    if (info->index_map == 0)
        return 0;

    info->indexToLocFormat = ttUSHORT((unsigned char *)data+info->head + 50);
    return 1;
}









static int32_t stbtt__GetGlyphGPOSInfoAdvance(const gl_font_t *info, int glyph1, int glyph2)
{
   uint16_t lookupListOffset;
   uint8_t *lookupList;
   uint16_t lookupCount;
   uint8_t *data;
   int32_t i, sti;

   if (!info->gpos) return 0;

   data = info->data + info->gpos;

   if (ttUSHORT(data+0) != 1) return 0; // Major version 1
   if (ttUSHORT(data+2) != 0) return 0; // Minor version 0

   lookupListOffset = ttUSHORT(data+8);
   lookupList = data + lookupListOffset;
   lookupCount = ttUSHORT(lookupList);

   for (i=0; i<lookupCount; ++i) {
      uint16_t lookupOffset = ttUSHORT(lookupList + 2 + 2 * i);
      uint8_t *lookupTable = lookupList + lookupOffset;

      uint16_t lookupType = ttUSHORT(lookupTable);
      uint16_t subTableCount = ttUSHORT(lookupTable + 4);
      uint8_t *subTableOffsets = lookupTable + 6;
      if (lookupType != 2) // Pair Adjustment Positioning Subtable
         continue;

      for (sti=0; sti<subTableCount; sti++) {
         uint16_t subtableOffset = ttUSHORT(subTableOffsets + 2 * sti);
         uint8_t *table = lookupTable + subtableOffset;
         uint16_t posFormat = ttUSHORT(table);
         uint16_t coverageOffset = ttUSHORT(table + 2);
         int32_t coverageIndex = stbtt__GetCoverageIndex(table + coverageOffset, glyph1);
         if (coverageIndex == -1) continue;

         switch (posFormat) {
            case 1: {
               int32_t l, r, m;
               int straw, needle;
               uint16_t valueFormat1 = ttUSHORT(table + 4);
               uint16_t valueFormat2 = ttUSHORT(table + 6);
               if (valueFormat1 == 4 && valueFormat2 == 0) { // Support more formats?
                  int32_t valueRecordPairSizeInBytes = 2;
                  uint16_t pairSetCount = ttUSHORT(table + 8);
                  uint16_t pairPosOffset = ttUSHORT(table + 10 + 2 * coverageIndex);
                  uint8_t *pairValueTable = table + pairPosOffset;
                  uint16_t pairValueCount = ttUSHORT(pairValueTable);
                  uint8_t *pairValueArray = pairValueTable + 2;

                  if (coverageIndex >= pairSetCount) return 0;

                  needle=glyph2;
                  r=pairValueCount-1;
                  l=0;

                  // Binary search.
                  while (l <= r) {
                     uint16_t secondGlyph;
                     uint8_t *pairValue;
                     m = (l + r) >> 1;
                     pairValue = pairValueArray + (2 + valueRecordPairSizeInBytes) * m;
                     secondGlyph = ttUSHORT(pairValue);
                     straw = secondGlyph;
                     if (needle < straw)
                        r = m - 1;
                     else if (needle > straw)
                        l = m + 1;
                     else {
                        int16_t xAdvance = ttSHORT(pairValue + 2);
                        return xAdvance;
                     }
                  }
               } else
                  return 0;
               break;
            }

            case 2: {
               uint16_t valueFormat1 = ttUSHORT(table + 4);
               uint16_t valueFormat2 = ttUSHORT(table + 6);
               if (valueFormat1 == 4 && valueFormat2 == 0) { // Support more formats?
                  uint16_t classDef1Offset = ttUSHORT(table + 8);
                  uint16_t classDef2Offset = ttUSHORT(table + 10);
                  int glyph1class = stbtt__GetGlyphClass(table + classDef1Offset, glyph1);
                  int glyph2class = stbtt__GetGlyphClass(table + classDef2Offset, glyph2);

                  uint16_t class1Count = ttUSHORT(table + 12);
                  uint16_t class2Count = ttUSHORT(table + 14);
                  uint8_t *class1Records, *class2Records;
                  int16_t xAdvance;

                  if (glyph1class < 0 || glyph1class >= class1Count) return 0; // malformed
                  if (glyph2class < 0 || glyph2class >= class2Count) return 0; // malformed

                  class1Records = table + 16;
                  class2Records = class1Records + 2 * (glyph1class * class2Count);
                  xAdvance = ttSHORT(class2Records + 2 * glyph2class);
                  return xAdvance;
               } else
                  return 0;
               break;
            }

            default:
               return 0; // Unsupported position format
         }
      }
   }

   return 0;
}


static int stbtt__GetGlyphKernInfoAdvance(const gl_font_t *info, int glyph1, int glyph2)
{
   uint8_t *data = info->data + info->kern;
   uint32_t needle, straw;
   int l, r, m;

   // we only look at the first table. it must be 'horizontal' and format 0.
   if (!info->kern)
      return 0;
   if (ttUSHORT(data+2) < 1) // number of tables, need at least 1
      return 0;
   if (ttUSHORT(data+8) != 1) // horizontal flag must be set in format
      return 0;

   l = 0;
   r = ttUSHORT(data+10) - 1;
   needle = glyph1 << 16 | glyph2;
   while (l <= r) {
      m = (l + r) >> 1;
      straw = ttULONG(data+18+(m*6)); // note: unaligned read
      if (needle < straw)
         r = m - 1;
      else if (needle > straw)
         l = m + 1;
      else
         return ttSHORT(data+22+(m*6));
   }
   return 0;
}

static int32_t stbtt__GetCoverageIndex(uint8_t *coverageTable, int glyph)
{
   uint16_t coverageFormat = ttUSHORT(coverageTable);
   switch (coverageFormat) {
      case 1: {
         uint16_t glyphCount = ttUSHORT(coverageTable + 2);

         // Binary search.
         int32_t l=0, r=glyphCount-1, m;
         int straw, needle=glyph;
         while (l <= r) {
            uint8_t *glyphArray = coverageTable + 4;
            uint16_t glyphID;
            m = (l + r) >> 1;
            glyphID = ttUSHORT(glyphArray + 2 * m);
            straw = glyphID;
            if (needle < straw)
               r = m - 1;
            else if (needle > straw)
               l = m + 1;
            else {
               return m;
            }
         }
         break;
      }

      case 2: {
         uint16_t rangeCount = ttUSHORT(coverageTable + 2);
         uint8_t *rangeArray = coverageTable + 4;

         // Binary search.
         int32_t l=0, r=rangeCount-1, m;
         int strawStart, strawEnd, needle=glyph;
         while (l <= r) {
            uint8_t *rangeRecord;
            m = (l + r) >> 1;
            rangeRecord = rangeArray + 6 * m;
            strawStart = ttUSHORT(rangeRecord);
            strawEnd = ttUSHORT(rangeRecord + 2);
            if (needle < strawStart)
               r = m - 1;
            else if (needle > strawEnd)
               l = m + 1;
            else {
               uint16_t startCoverageIndex = ttUSHORT(rangeRecord + 4);
               return startCoverageIndex + glyph - strawStart;
            }
         }
         break;
      }

      default: return -1; // unsupported
   }

   return -1;
}

static int32_t  stbtt__GetGlyphClass(uint8_t *classDefTable, int glyph)
{
   uint16_t classDefFormat = ttUSHORT(classDefTable);
   switch (classDefFormat)
   {
      case 1: {
         uint16_t startGlyphID = ttUSHORT(classDefTable + 2);
         uint16_t glyphCount = ttUSHORT(classDefTable + 4);
         uint8_t *classDef1ValueArray = classDefTable + 6;

         if (glyph >= startGlyphID && glyph < startGlyphID + glyphCount)
            return (int32_t)ttUSHORT(classDef1ValueArray + 2 * (glyph - startGlyphID));
         break;
      }

      case 2: {
         uint16_t classRangeCount = ttUSHORT(classDefTable + 2);
         uint8_t *classRangeRecords = classDefTable + 4;

         // Binary search.
         int32_t l=0, r=classRangeCount-1, m;
         int strawStart, strawEnd, needle=glyph;
         while (l <= r) {
            uint8_t *classRangeRecord;
            m = (l + r) >> 1;
            classRangeRecord = classRangeRecords + 6 * m;
            strawStart = ttUSHORT(classRangeRecord);
            strawEnd = ttUSHORT(classRangeRecord + 2);
            if (needle < strawStart)
               r = m - 1;
            else if (needle > strawEnd)
               l = m + 1;
            else
               return (int32_t)ttUSHORT(classRangeRecord + 4);
         }
         break;
      }

      default:
         return -1; // Unsupported definition type, return an error.
   }

   // "All glyphs not assigned to a class fall into class 0". (OpenType spec)
   return 0;
}




int stbtt_GetGlyphKernAdvance(const gl_font_t *info, int g1, int g2)
{
   int xAdvance = 0;

   if (info->gpos)
      xAdvance += stbtt__GetGlyphGPOSInfoAdvance(info, g1, g2);
   else if (info->kern)
      xAdvance += stbtt__GetGlyphKernInfoAdvance(info, g1, g2);

   return xAdvance;
}

int stbtt_GetCodepointKernAdvance(const gl_font_t *info, int ch1, int ch2)
{
   if (!info->kern && !info->gpos) // if no kerning table, don't waste time looking up both codepoint->glyphs
      return 0;
   return stbtt_GetGlyphKernAdvance(info, stbtt_FindGlyphIndex((gl_font_t*)info,ch1), stbtt_FindGlyphIndex((gl_font_t*)info,ch2));
}
